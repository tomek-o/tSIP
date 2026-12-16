//---------------------------------------------------------------------------

#include <vcl.h>
#pragma hdrstop                                                                                        

#include "UaMain.h"
#include "UaConf.h"
#include "ControlQueue.h"
#include "Command.h"
#include "CallbackQueue.h"
#include "Calls.h"
#include "Callback.h"
#include "Settings.h"
#include "NetInterfaces.h"
#include "Paths.h"
#include "VideoRawDump.h"
#include <re.h>
#include <rem.h>
#include "baresip.h"
#include "Log.h"
#include "UaPublish.h"
#include "common/Utilities.h"
#include "common/StaticCheck.h"
#include "Branding.h"
#include <assert.h>
#include <map>
#include <vector>

#pragma package(smart_init)


inline void strncpyz(char* dst, const char* src, int dstsize) {
	strncpy(dst, src, dstsize);
	dst[dstsize-1] = '\0';
}

namespace {
	std::vector<AnsiString> audioCodecs;
	volatile bool audioCodecsAvailable = false;

	std::vector<AnsiString> videoCodecs;
	volatile bool videoCodecsAvailable = false;

	// AV if this map is placed inside app structure; BC++ bug?
	std::map<unsigned int, struct call*> calls;
	struct call* findCall(unsigned int uid)
	{
		std::map<unsigned int, struct call*>::iterator iter;
		if (uid == 0)
			return NULL;
		if (calls.empty())
			return NULL;
		iter = calls.find(uid);
		if (iter != calls.end())
			return iter->second;
		return NULL;
	}
	void removeCall(unsigned int uid)
	{
#ifdef USE_VIDEO
		// call is going away: close its raw dump file (also on local hangup)
		VideoRawDump::StopForCall(uid);
#endif
		std::map<unsigned int, struct call*>::iterator iter = calls.find(uid);
		if (iter != calls.end())
		{
			calls.erase(iter);
		}
		else
		{
			LOG("UaMain: could not erase call %u from map!\n", uid); 
		}
	}

	struct App {
		uint32_t n_uas;       /**< Number of User Agents           */
		bool terminating;     /**< Application is terminating flag */
	} app;

	/** Paging TX streams (call subtype), key: call uid - UA thread only */
	std::map<unsigned int, struct paging_tx*> streams;
	struct paging_tx* findStream(unsigned int uid)
	{
		std::map<unsigned int, struct paging_tx*>::iterator iter = streams.find(uid);
		if (iter != streams.end())
			return iter->second;
		return NULL;
	}
	/** Stop all streams; each one is removed from map by paging_tx_handler */
	void hangupAllStreams(void)
	{
		std::vector<struct paging_tx*> txs;
		std::map<unsigned int, struct paging_tx*>::iterator iter;
		for (iter = streams.begin(); iter != streams.end(); ++iter)
			txs.push_back(iter->second);
		for (unsigned int i=0; i<txs.size(); i++)
			paging_tx_hangup(txs[i]);
	}

	/** User agents, index = account id; NULL for disabled account
		or account that could not be added */
	std::vector<struct ua*> uas;

	/** Escaping text to be added as display name
		Rules:
		\ -> \\
		" -> \"
	*/
	AnsiString EscapeDisplayName(AnsiString dn)
	{
		AnsiString ret;
		for (int i=1; i<=dn.Length(); i++)
		{
			char c = dn[i];
			if (c == '\\')
			{
				ret += '\\';
			}
			else if (c == '"')
			{
				ret += '\\';
			}
			ret += c;
		}
		return ret;
	}

	AnsiString GetFullPath(AnsiString file)
	{
		AnsiString full;
		full.sprintf("%s\\%s", Paths::GetProfileDir().c_str(), file.c_str());
		if (FileExists(full) == false)
			full = file;
		return full;
	}
}

//---------------------------------------------------------------------------
class Worker : public TThread
{
private:
protected:
	void __fastcall Execute();
public:
	__fastcall Worker(bool CreateSuspended);
};


#define DEBUG_MODULE "UaMain"
#define DEBUG_LEVEL 6
#include <re_dbg.h>

/** Get ua for account; falls back to first available ua if account
	is not valid / disabled (e.g. old scripts / plugins using account 0)
*/
static struct ua* ua_for_account(int accountId) {
	if (accountId >= 0 && accountId < (int)uas.size() && uas[accountId])
		return uas[accountId];
	for (unsigned int i=0; i<uas.size(); i++) {
		if (uas[i])
			return uas[i];
	}
	return NULL;
}

/** User agent of exactly this account, NULL if not available (no fallback to another account) */
static struct ua* ua_for_account_strict(int accountId) {
	if (accountId >= 0 && accountId < (int)uas.size())
		return uas[accountId];
	return NULL;
}

static struct ua* ua_cur(void) {
	return ua_for_account(0);
}

/** Get account id for ua, -1 if not found */
static int account_for_ua(const struct ua *ua) {
	if (!ua)
		return -1;	// would match a disabled account (NULL slot)
	for (unsigned int i=0; i<uas.size(); i++) {
		if (uas[i] == ua)
			return i;
	}
	return -1;
}

/** Get ua that call belongs to */
static struct ua* ua_for_call(const struct call *call) {
	struct ua *ua = call ? call_get_ua(call) : NULL;
	return ua ? ua : ua_cur();
}

static bool appRestart = false;
static bool appQuit = false;

/** Collect RTP statistics of call audio stream and pass them to the application; call before the call is released */
static void reportRtpSummary(unsigned int callUid, const struct call *call)
{
	struct rtp_summary sum;
	if (!call || callUid == 0 || call_rtp_summary(call, &sum) != 0)
		return;
	RtpSummary rtp;
	rtp.valid = true;
	rtp.txPackets = sum.tx_packets;
	rtp.rxPackets = sum.rx_packets;
	rtp.txBytes = static_cast<unsigned int>(sum.tx_bytes);
	rtp.rxBytes = static_cast<unsigned int>(sum.rx_bytes);
	rtp.rtcpValid = sum.rtcp_valid;
	rtp.rtcpRxLost = sum.rtcp_rx_lost;
	rtp.rtcpTxLost = sum.rtcp_tx_lost;
	rtp.rtcpRxJitterUs = sum.rtcp_rx_jitter_us;
	rtp.rtcpTxJitterUs = sum.rtcp_tx_jitter_us;
	rtp.jbufValid = sum.jbuf_valid;
	rtp.jbufLate = sum.jbuf_late;
	rtp.jbufLost = sum.jbuf_lost;
	rtp.jbufOos = sum.jbuf_oos;
	rtp.jbufDups = sum.jbuf_dups;
	rtp.jbufOverflow = sum.jbuf_overflow;
	rtp.jbufUnderflow = sum.jbuf_underflow;
	rtp.jbufFlush = sum.jbuf_flush;
	rtp.rxBufUnderrun = sum.rx_buf_underrun;
	rtp.rxBufOverrun = sum.rx_buf_overrun;
	rtp.txBufUnderrun = sum.tx_buf_underrun;
	rtp.txBufOverrun = sum.tx_buf_overrun;
	rtp.txBurst = sum.tx_burst;
	rtp.txLate = sum.tx_late;
	rtp.txMaxGapMs = sum.tx_max_gap_ms;
	UA_CB->CallRtpSummary(callUid, rtp);
}

static void ua_event_handler(struct ua *ua, enum ua_event ev,
	struct call *call, const char *prm, void *arg)
{
	Callback::ua_state_e state;
	Callback::reg_state_e reg_state;
	const int accountId = account_for_ua(ua);

	const char* peer_name = "";
	int scode = 0;
	int callUid = 0;
	if (call)
	{
		peer_name = call_peername(call);
		if (peer_name == NULL)
			peer_name = "";
		scode = call_scode(call);
		callUid = call_get_uid(call);
	}

	switch (ev)
	{
	case UA_EVENT_CALL_INCOMING:
		{
			const char* initial_rx_invite = call_initial_rx_invite(call);
			if (initial_rx_invite == NULL)
				initial_rx_invite = "";

			state = Callback::CALL_STATE_INCOMING;

			Call* appCall = Calls::Alloc();
			calls[appCall->uid] = call;
			call_set_uid(call, appCall->uid);

			const char* alert_info = call_alert_info(call);
			if (alert_info == NULL)
				alert_info = "";

			const char* access_url = call_access_url(call);
			if (access_url == NULL)
				access_url = "";

			const char* pai_peer_uri = call_pai_peeruri(call);
			if (pai_peer_uri == NULL)
				pai_peer_uri = "";

			const char* pai_peer_name = call_pai_peername(call);
			if (pai_peer_name == NULL)
				pai_peer_name = "";

			UA_CB->ChangeCallState(appCall->uid, state, prm, peer_name, scode, call_answer_after(call), alert_info, access_url, call_access_url_mode(call), pai_peer_uri, pai_peer_name, "", initial_rx_invite, accountId);
			break;
		}
	case UA_EVENT_CALL_RINGING:
		state = Callback::CALL_STATE_RINGING;
		UA_CB->ChangeCallState(callUid, state, prm, peer_name, scode,  -1, "", "", -1, "", "", "", "");
		break;
	case UA_EVENT_CALL_TRYING:
		state = Callback::CALL_STATE_TRYING;
		UA_CB->ChangeCallState(callUid, state, prm, peer_name, scode,  -1, "", "", -1, "", "", "", "");
		break;
	case UA_EVENT_CALL_OUTGOING:
		state = Callback::CALL_STATE_OUTGOING;
		UA_CB->ChangeCallState(callUid, state, prm, peer_name, scode,  -1, "", "", -1, "", "", "", "");
		if (appSettings.uaConf.startAudioSourceAtCallStart)
		{
			call_start_audio_extra_source(call);
		}
		break;
	case UA_EVENT_CALL_PROGRESS:
		state = Callback::CALL_STATE_PROGRESS;
		UA_CB->ChangeCallState(callUid, state, prm, peer_name, scode,  -1, "", "", -1, "", "", "", "");
		break;
	case UA_EVENT_CALL_ESTABLISHED:
		{
			state = Callback::CALL_STATE_ESTABLISHED;
			const char* pai_peer_uri = call_pai_peeruri(call);
			if (pai_peer_uri == NULL)
				pai_peer_uri = "";

			const char* pai_peer_name = call_pai_peername(call);
			if (pai_peer_name == NULL)
				pai_peer_name = "";

			const char* codec_name = "";
			const struct audio* au = call_audio(call);
			if (au) {
				softvol_meter_bind(au, callUid);
				const char* name = audio_get_rx_aucodec_name(au);
				if (name)
					codec_name = name;
			}

			UA_CB->ChangeCallState(callUid, state, prm, peer_name, scode,  -1, "", "", -1, pai_peer_uri, pai_peer_name, codec_name, "");
		}
		break;
	case UA_EVENT_CALL_CLOSED:
		if (callUid > 0)
		{
			state = Callback::CALL_STATE_CLOSED;
			reportRtpSummary(callUid, call);
			UA_CB->ChangeCallState(callUid, state, prm, peer_name, scode,  -1, "", "", -1, "", "", "", "");
		#ifdef USE_VIDEO
			VideoRawDump::StopForCall(callUid);
		#endif
			removeCall(callUid);
		}
		else
		{
			LOG("Ignoring UA_EVENT_CALL_CLOSED (callUid = %u)\n", callUid);
		}
		break;
	case UA_EVENT_CALL_DTMF_START:
		UA_CB->ChangeCallDtmfState(callUid, prm, true);
		break;
	case UA_EVENT_CALL_DTMF_END:
		UA_CB->ChangeCallDtmfState(callUid, prm, false);
		break;
	case UA_EVENT_CALL_TRANSFER:
		state = Callback::CALL_STATE_TRANSFER;
		UA_CB->ChangeCallState(callUid, state, prm, peer_name, scode, -1, "", "", -1, "", "", "", "");
		break;
	case UA_EVENT_CALL_TRANSFER_OOD:
		state = Callback::CALL_STATE_TRANSFER_OOD;
		UA_CB->ChangeCallState(callUid, state, prm, peer_name, scode, -1, "", "", -1, "", "", "", "");
		break;
	case UA_EVENT_CALL_REINVITE_RECEIVED:
	case UA_EVENT_CALL_UPDATE_RECEIVED:
		{
			const char* pai_peer_uri = call_pai_peeruri(call);
			if (pai_peer_uri == NULL)
				pai_peer_uri = "";

			const char* pai_peer_name = call_pai_peername(call);
			if (pai_peer_name == NULL)
				pai_peer_name = "";

			UA_CB->OnReinviteReceived(callUid, prm, peer_name, pai_peer_uri, pai_peer_name);
		}
		break;
	case UA_EVENT_REGISTERING:
		reg_state = Callback::REG_STATE_REGISTERING;
		UA_CB->ChangeRegState(accountId, reg_state, prm);
		break;
	case UA_EVENT_REGISTER_OK:
		reg_state = Callback::REG_STATE_REGISTER_OK;
		UA_CB->ChangeRegState(accountId, reg_state, prm);
		break;
	case UA_EVENT_REGISTER_FAIL:
		reg_state = Callback::REG_STATE_REGISTER_FAIL;
		UA_CB->ChangeRegState(accountId, reg_state, prm);
		break;
	case UA_EVENT_UNREGISTERING:
		reg_state = Callback::REG_STATE_UNREGISTERING;
		UA_CB->ChangeRegState(accountId, reg_state, prm);
		break;
	case UA_EVENT_UNREGISTER_OK:
		reg_state = Callback::REG_STATE_UNREGISTER_OK;
		UA_CB->ChangeRegState(accountId, reg_state, prm);
		break;
	case UA_EVENT_UNREGISTER_FAIL:
		reg_state = Callback::REG_STATE_UNREGISTER_FAIL;
		UA_CB->ChangeRegState(accountId, reg_state, prm);
		break;
	case UA_EVENT_AUDIO_ERROR:
	{
		// prm: "<error code>,<text>"; error code 0: end of file (e.g. aufile)
		int errorCode = prm ? atoi(prm) : 0;
		const char *comma = prm ? strchr(prm, ',') : NULL;
		UA_CB->NotifyAudioError(callUid, errorCode, comma ? comma + 1 : "");
		break;
	}
	default:
		assert(!"Unhandled UA event");
	}

}

static void publish_response_handler(int err, const struct sip_msg *msg, void *arg)
{
	const int accountId = reinterpret_cast<int>(arg) - 1;
	if (err || !msg) {
		DEBUG_WARNING("PUBLISH: no reply (%m)\n", err);
		UaPublish::Reply(accountId, 0, "", 0);
		return;
	}
	const struct sip_hdr *etagHdr = sip_msg_hdr(msg, SIP_HDR_SIP_ETAG);
	const struct sip_hdr *expiresHdr = sip_msg_hdr(msg, SIP_HDR_EXPIRES);
	std::string etag = etagHdr ? std::string(etagHdr->val.p, etagHdr->val.l) : std::string();
	unsigned int expires = expiresHdr ? pl_u32(&expiresHdr->val) : 0;
	DEBUG_INFO("PUBLISH reply: %u %r\n", msg->scode, &msg->reason);
	UaPublish::Reply(accountId, msg->scode, etag, expires);
}

static void custom_req_response_handler(int err, const struct sip_msg *msg, void *arg)
{
	int requestUid = reinterpret_cast<int>(arg);
	(void)arg;
	AnsiString replyText;

	if (err) {
		DEBUG_WARNING("custom request uid %d reply error: %m\n", requestUid, err);
	} else if (msg) {
		if (msg->scode < 200) {
			DEBUG_INFO("Reply for custom request uid %d: scode = %d\n", requestUid, msg->scode);
		} else 	if (msg->scode < 300) {
		#if 0
			mbuf_set_pos(msg->mb, 0);
			DEBUG_INFO("----- Reply for custom request uid %d to %r -----\n%b",
				 requestUid,
				 &(msg->to.auri), mbuf_buf(msg->mb),
				 mbuf_get_left(msg->mb));
		#else
			DEBUG_INFO("Reply for custom request uid %d: scode = %d\n", requestUid, msg->scode);
		#endif
		} else {
			DEBUG_WARNING("%r: custom request %d failed: %u %r\n", &(msg->to.auri), requestUid,
				msg->scode, &msg->reason);
		}
		// copy whole reply text
		mbuf_set_pos(msg->mb, 0);
		int length = mbuf_get_left(msg->mb);
		char *ptr = (char*)mbuf_buf(msg->mb);
		replyText.SetLength(length);
		memcpy(&replyText[1], ptr, length);
	}

	UA_CB->NotifyCustomRequestStatus(requestUid, err, msg?msg->scode:0, replyText);	
}

static int ua_add(struct ua **uap, const struct pl *addr, const char *pwd, const char *cuser)
{
	char buf[1024];
	int err;

	pl_strcpy(addr, buf, sizeof(buf));
	/** \note Do not pass stack variable as a ua argument, its value
		would be overwritten on object destruction! */
	err = ua_alloc(uap, buf, pwd, cuser);
	if (err)
		return err;

	return err;
}

/* re_printf() output: level 1 is the default, RE_PRINT_LEVEL_SIP marks SIP message traces */
extern "C" void on_log(int level, const char *p)
{
	LOGL(level == RE_PRINT_LEVEL_SIP ? LogLevelSip : LogLevelInfo, "re", "%s", p);
}

/* re debug output (dbg_printf), re level mapped to tSIP level */
extern "C" void on_dbg(int level, const char *p, size_t len, void *arg)
{
	int tsipLevel;

	if (level <= DBG_ERR)
		tsipLevel = LogLevelError;
	else if (level == DBG_WARNING)
		tsipLevel = LogLevelWarning;
	else if (level <= DBG_INFO)
		tsipLevel = LogLevelInfo;
	else
		tsipLevel = LogLevelDebug;

	LOGL(tsipLevel, "re", "%s", p);
}

extern "C" int dialog_info_handler(int id, const struct dialog_data *ddata, unsigned int ddata_cnt)
{
	UA_CB->ChangeDlgInfoState(id, ddata, ddata_cnt);
	return 0;
}

extern "C" int presence_handler(int id, enum presence_status status, const char *note)
{
	UA_CB->ChangePresenceState(id, status, note);
	return 0;
}


extern "C" int unsolicited_mwi_handler(struct sipevent_sock *sock, const struct sip_msg *msg) {
	if (msg->mb) {
		struct pl body;
		pl_set_mbuf(&body, msg->mb);
		// RFC 3842
		// Voice-Message: new/old (urgent new/old)
		//
		//  Messages-Waiting: yes
		//  Message-Account: sip:[service]@[local_ip]
		//  Voice-Message: 2/8 (0/2)
		re_printf("Received MWI:\n%r\n", &body);
		char bodyz[1024];
		if (body.l < sizeof(bodyz))
		{
			memcpy(bodyz, body.p, body.l);
			bodyz[body.l] = '\0';
			const char *vm = strstr(bodyz, "Voice-Message");
			if (vm)
			{
				const char* colon = strchr(vm, ':');
				if (colon)
				{
					colon++;
					int newmsg, oldmsg;
					if (sscanf(colon, "%d/%d", &newmsg, &oldmsg) == 2)
					{
						LOG("Messages: %d new, %d old\n", newmsg, oldmsg);
						struct ua *ua = uag_find(&msg->uri.user);
						int accountId = account_for_ua(ua);
						UA_CB->ChangeMwiState(newmsg, oldmsg, accountId >= 0 ? accountId : 0);
					}
				}
			}
		}
		else
		{
			LOG("Body size too large!\n");
		}
	}
	sip_reply(sipevent_sock_sip(sock), msg, 200, "OK");
	return 0;
}

/** Handle NOTIFY with "Event: talk" (some CRM integration through asterisk AMI)
*/
extern "C" int unsolicited_event_talk_handler(struct sipevent_sock *sock, const struct sip_msg *msg) {
	UA_CB->NotifyEventTalk();
	sip_reply(sipevent_sock_sip(sock), msg, 200, "OK");
	return 0;
}


extern "C" int paging_tx_handler(enum paging_tx_event ev, struct paging_tx *tx, void *arg)
{
	switch (ev)
	{
	case PAGING_TX_STOPPED: {
		unsigned int uid = (unsigned int)arg;
		std::map<unsigned int, struct paging_tx*>::iterator iter = streams.find(uid);
		if (iter == streams.end() || iter->second != tx)
		{
			// not started (paging_tx_start failed) - owner derefs it
			break;
		}
		streams.erase(iter);
		mem_deref(tx);
		// stream is a call subtype: closed like a call
		UA_CB->ChangeCallState(uid, Callback::CALL_STATE_CLOSED, "", "", 0, -1, "", "", -1, "", "", "", "");
		UA_CB->ChangePagingTxState(uid, Callback::PAGING_TX_ENDED);
		break;
	}
	default:
		assert(!"Unhandled paging TX message");
	}
	return 0;
}

static int print_handler_log(const char *p, size_t size, void *arg)
{
	(void)arg;
	// re_hprintf() calls this once per format piece, so one line can arrive in
	// several calls: collect the text and log each complete line as one entry
	static std::string pending;
	// p is not NUL-terminated (e.g. single padding character or local buffer
	// in re print.c) - copy exactly size bytes, no "%.*s" formatting
	pending.append(p, size);
	size_t nl;
	while ((nl = pending.find('\n')) != std::string::npos) {
		const std::string line(pending.c_str(), nl);
		LOGL(LogLevelInfo, "re", "%s\n", line.c_str());
		pending.erase(0, nl + 1);
	}
	return 0;
}

static void simple_message_recv_handler(struct ua *ua, const struct pl *peer,
	const struct pl *ctype, struct mbuf *body, void *arg,
    int *reply_code, const char** reply_reason, int *do_not_reply)
{
	LOG("message received\n");
	AnsiString caller, contentType, asBody;
	caller.SetLength(peer->l);
	memcpy(&caller[1], peer->p, peer->l);
	contentType.SetLength(ctype->l);
	memcpy(&contentType[1], ctype->p, ctype->l);

	//mbuf_set_pos(body, 0);
	int length = mbuf_get_left(body);
	char *ptr = (char*)mbuf_buf(body);
	asBody.SetLength(length);
	memcpy(&asBody[1], ptr, length);

	struct config * cfg = conf_config();
	*reply_code = cfg->messages.reply_code;
	*reply_reason = cfg->messages.reply_reason;
	*do_not_reply = cfg->messages.do_not_reply;

	UA_CB->OnMessageReceived(caller, contentType, asBody, account_for_ua(ua));
}

static void simple_message_response_handler(int err, const struct sip_msg *msg, void *resp_callback_arg)
{
	int requestId = reinterpret_cast<int>(resp_callback_arg);
#if 0
	if (err) {
		DEBUG_WARNING("MESSAGE %d response handler: error = %d\n", requestId, err);
	} else {
		if (msg->scode >= 300) {
			DEBUG_INFO("MESSAGE %d response: code %u, reason: %r\n", requestId, msg->scode, &msg->reason);
		}
	}
#endif
	AnsiString reason;
	if (msg && (msg->reason.l > 0))
	{
		//reason.sprintf("%.*s", msg->reason.l, msg->reason.p);
		reason.SetLength(msg->reason.l);
		memcpy(&reason[1], msg->reason.p, msg->reason.l);
	}
	UA_CB->OnMessageStatus(requestId, err, msg?msg->scode:0, reason);
}

static void recorder_state_handler(struct recorder_st *recorder, enum recorder_state state) {
	DEBUG_INFO("recorder %p (call uid %u) state changed to %d\n", recorder, recorder_get_call_uid(recorder), static_cast<int>(state));
	STATIC_CHECK(RECORDER_STATE_IDLE == Callback::RECORDER_STATE_IDLE, EnumMismatch);
	STATIC_CHECK(RECORDER_STATE_ACTIVE == Callback::RECORDER_STATE_ACTIVE, EnumMismatch);
	STATIC_CHECK(RECORDER_STATE_PAUSED == Callback::RECORDER_STATE_PAUSED, EnumMismatch);
	UA_CB->ChangeRecorderState(recorder_get_call_uid(recorder), static_cast<Callback::rec_state_e>(state));
}

static void zrtp_state_handler(int session_id, unsigned int call_uid, struct zrtp_st *st)
{
	//DEBUG_WARNING("ZRTP state changed: session_id %d, active = %d, sas [%s], cipher [%s], verified = %d\n",
	//	session_id, static_cast<int>(st->active), st->sas, st->cipher, static_cast<int>(st->verified));
	Callback::Zrtp zrtp;
	zrtp.sessionId = session_id;
	zrtp.callUid = call_uid;
	zrtp.active = st->active;
	zrtp.sas = st->sas;
	zrtp.cipher = st->cipher;
	zrtp.verified = st->verified;
	UA_CB->ChangeEncryptionState(zrtp);
}

/** Presence of the local user reported to subscribers (presence server): what was requested for PUBLISH of the account */
static void presence_server_status_handler(const struct ua *ua, enum presence_status *status, char *note, size_t note_size)
{
	UaPublish::Presence presence;
	if (UaPublish::Get(account_for_ua(ua), presence) && presence.active)
	{
		*status = presence.open ? PRESENCE_OPEN : PRESENCE_CLOSED;
		strncpyz(note, presence.note.c_str(), note_size);
	}
}

static int app_init(void)
{
	int err;
	static struct re_printf pf_log = {print_handler_log, NULL};	

	memset(&app, 0, sizeof(app));

	print_handler_set(on_log);

	/* Initialise System library */
	err = libre_init();
	if (err)
		return err;

	dbg_init(DBG_INFO, DBG_NONE);
	dbg_handler_set(on_dbg, NULL);

	/* Initialise dynamic modules */
	mod_init();

	struct config * cfg = conf_config();

	strncpyz(cfg->audio.src_mod, appSettings.uaConf.audioCfgSrc.mod.c_str(), sizeof(cfg->audio.src_mod));

	if (appSettings.uaConf.audioCfgSrc.mod != AudioModules::aufile &&
		appSettings.uaConf.audioCfgSrc.mod != AudioModules::aufileMm &&
		appSettings.uaConf.audioCfgSrc.mod != AudioModules::avformat)
	{
		strncpyz(cfg->audio.src_dev, appSettings.uaConf.audioCfgSrc.dev.c_str(), sizeof(cfg->audio.src_dev));
	}
	else
	{
		strncpyz(cfg->audio.src_dev, GetFullPath(appSettings.uaConf.audioCfgSrc.wavefile.c_str()).c_str(), sizeof(cfg->audio.src_dev));
	}
	strncpyz(cfg->audio.play_mod, appSettings.uaConf.audioCfgPlay.mod.c_str(), sizeof(cfg->audio.play_mod));
	strncpyz(cfg->audio.play_dev, appSettings.uaConf.audioCfgPlay.dev.c_str(), sizeof(cfg->audio.play_dev));
	strncpyz(cfg->audio.alert_mod, appSettings.uaConf.audioCfgAlert.mod.c_str(), sizeof(cfg->audio.alert_mod));
	strncpyz(cfg->audio.alert_dev, appSettings.uaConf.audioCfgAlert.dev.c_str(), sizeof(cfg->audio.alert_dev));
	cfg->audio.alert_volume = appSettings.uaConf.audioCfgAlert.volume;
	strncpyz(cfg->audio.ring_mod, appSettings.uaConf.audioCfgRing.mod.c_str(), sizeof(cfg->audio.ring_mod));
	strncpyz(cfg->audio.ring_dev, appSettings.uaConf.audioCfgRing.dev.c_str(), sizeof(cfg->audio.ring_dev));
	cfg->audio.ring_volume = appSettings.uaConf.audioCfgRing.volume;
	cfg->audio.ring_volume_multi = appSettings.uaConf.audioCfgRing.volumeMulti;

	cfg->audio.softvol_tx = appSettings.uaConf.audioSoftVol.tx;
	cfg->audio.softvol_rx = appSettings.uaConf.audioSoftVol.rx;

	cfg->aec = (config::e_aec)appSettings.uaConf.aec;

	cfg->webrtc.msInSndCardBuf = appSettings.uaConf.webrtcAec.msInSndCardBuf;
	cfg->webrtc.skew = appSettings.uaConf.webrtcAec.skew;

	{
		const UaConf::Opus &opus = appSettings.uaConf.opus;
		cfg->opus.stereo = opus.stereo;
		cfg->opus.sprop_stereo = opus.spropStereo;
		cfg->opus.set_bitrate = opus.setBitrate;
		cfg->opus.bitrate = opus.bitrate;
		cfg->opus.set_samplerate = opus.samplerate;
		cfg->opus.set_cbr = opus.setCbr;
		cfg->opus.cbr = opus.cbr;
		cfg->opus.set_inband_fec = opus.setInbandFec;
		cfg->opus.inband_fec = opus.inbandFec;
		cfg->opus.set_dtx = opus.setDtx;
		cfg->opus.dtx = opus.dtx;
		cfg->opus.mirror = opus.mirror;
		cfg->opus.complexity = opus.complexity;
		cfg->opus.set_application = opus.setApplication;
		cfg->opus.application = static_cast<e_opus_application>(opus.application);
		cfg->opus.set_packet_loss = opus.setPacketLoss;
		cfg->opus.packet_loss = opus.packetLoss;
	}

	{
		const UaConf::Zrtp &zrtp = appSettings.uaConf.zrtp;
		cfg->zrtp.start_parallel = zrtp.startParallel;
		strncpyz(cfg->zrtp.zid_filename, (Paths::GetProfileDir() + "\\zrtp.zid").c_str(), sizeof(cfg->zrtp.zid_filename));
	}

	{
		const UaConf::Sip &sip = appSettings.uaConf.sip;
		cfg->subsrv.presence = sip.presenceServer;
		cfg->subsrv.dialog = sip.dialogServer;
		cfg->subsrv.dialog_identity = sip.dialogIdentity;
		strncpyz(cfg->subsrv.allow_from, sip.subscribeAllowFrom.c_str(), sizeof(cfg->subsrv.allow_from));
	}

	{
		const UaConf::Tls &tls = appSettings.uaConf.tls;
		if (tls.certificate != "")
		{
			strncpyz(cfg->sip.cert, (Paths::GetProfileDir() + "\\certificates\\" + tls.certificate.c_str()).c_str(), sizeof(cfg->sip.cert));
		}
		if (tls.caFile != "")
		{
			strncpyz(cfg->sip.cafile, (Paths::GetProfileDir() + "\\certificates\\" + tls.caFile.c_str()).c_str(), sizeof(cfg->sip.cafile));
		}
		cfg->sip.use_windows_root_ca_store = tls.useWindowsRootCaStore;
		cfg->sip.verify_server = tls.verifyServer;
	}

	strncpyz(cfg->sip.local, appSettings.uaConf.netLocal.c_str(), sizeof(cfg->sip.local));
	if (appSettings.uaConf.netIfName.size() > 0) {
		strncpyz(cfg->net.ifname, appSettings.uaConf.netIfName.c_str(), sizeof(cfg->net.ifname));
	} else {
		// try to avoid VirtualBox interface
		cfg->net.ifname[0] = '\0';
		std::vector<NetInterface> interfaces;
		GetNetInterfaces(interfaces);
		if (!interfaces.empty()) {
			static const char* APIPA_PREFIX = "169.254.";
			for (unsigned int i=0; i<interfaces.size(); i++) {
				const NetInterface &netIf = interfaces[i];
				if (netIf.ip == "0.0.0.0" || strncmp(netIf.ip.c_str(), APIPA_PREFIX, strlen(APIPA_PREFIX)) == 0) {
					continue;
				}
			#if 0
				if (netIf.ip == "192.168.56.1") {	// VirtualBox default IP
					continue;
				}
			#endif
				AnsiString driverName = GetNetAdapterDriverName(netIf.name);
				if (driverName.Pos("VirtualBox") > 0 ||
					driverName.Pos("VMware") > 0 ||
					driverName.Pos("Hyper-V") > 0 ||
					driverName.Pos("Virtual Ethernet") > 0) {
					continue;
				}
				DEBUG_INFO("No adapter specified in config, network adapter [%s] seems to be valid to bind\n", driverName.c_str());
				strncpyz(cfg->net.ifname, netIf.name.c_str(), sizeof(cfg->net.ifname));
				break;
			}
		}
	}

	LOG("");	// add optional timestamp before net_debug logs
	net_debug(&pf_log, NULL);

	cfg->avt.rtp_ports.min = appSettings.uaConf.avt.portMin;
	cfg->avt.rtp_ports.max = appSettings.uaConf.avt.portMax;
	cfg->avt.jbuf_del.min = appSettings.uaConf.avt.jbufDelayMin;
	cfg->avt.jbuf_del.max = appSettings.uaConf.avt.jbufDelayMax;
	cfg->avt.rtp_timeout = appSettings.uaConf.avt.rtpTimeout;
	cfg->avt.no_ip_bind = appSettings.uaConf.noIpBind;

	cfg->messages.reply_code = appSettings.uaConf.messages.replyCode;
	strncpyz(cfg->messages.reply_reason, appSettings.uaConf.messages.replyReason.c_str(), sizeof(cfg->messages.reply_reason));
	cfg->messages.do_not_reply = appSettings.uaConf.messages.doNotReply;

	cfg->recording.enabled = appSettings.uaConf.recording.enabled;

	cfg->call.local_timeout = appSettings.uaConf.incomingCallLocalTimeout;

	cfg->audio_preproc_tx.enabled = appSettings.uaConf.audioPreprocTx.enabled;
	cfg->audio_preproc_tx.denoise_enabled = appSettings.uaConf.audioPreprocTx.denoiseEnabled;
	cfg->audio_preproc_tx.agc_enabled = appSettings.uaConf.audioPreprocTx.agcEnabled;
	cfg->audio_preproc_tx.vad_enabled = appSettings.uaConf.audioPreprocTx.vadEnabled;
	cfg->audio_preproc_tx.dereverb_enabled = appSettings.uaConf.audioPreprocTx.dereverbEnabled;
	cfg->audio_preproc_tx.agc_level = appSettings.uaConf.audioPreprocTx.agcLevel;

	cfg->audio.agc_rx.enabled = appSettings.uaConf.audioAgcRx.enabled;
	cfg->audio.agc_rx.target = appSettings.uaConf.audioAgcRx.target;
	cfg->audio.agc_rx.max_gain = appSettings.uaConf.audioAgcRx.maxGain;
	cfg->audio.agc_rx.attack_rate = appSettings.uaConf.audioAgcRx.attackRate;
	cfg->audio.agc_rx.release_rate = appSettings.uaConf.audioAgcRx.releaseRate;

	cfg->audio.gate_tx.enabled = appSettings.uaConf.audioGateTx.enabled;
	cfg->audio.gate_tx.close_threshold = appSettings.uaConf.audioGateTx.closeThreshold;
	cfg->audio.gate_tx.hold_ms = appSettings.uaConf.audioGateTx.holdMs;
	cfg->audio.gate_tx.attack_ms = appSettings.uaConf.audioGateTx.attackMs;
	cfg->audio.gate_tx.release_ms = appSettings.uaConf.audioGateTx.releaseMs;

	cfg->audio.portaudioInSuggestedLatency = appSettings.uaConf.audioPortaudio.inSuggestedLatency;
	cfg->audio.portaudioOutSuggestedLatency = appSettings.uaConf.audioPortaudio.outSuggestedLatency;

	cfg->audio.loop_ring_without_silence = appSettings.uaConf.loopRingWithoutSilence;
#ifdef USE_VIDEO
	strncpyz(cfg->video.src_mod, appSettings.uaConf.video.videoSource.mod.c_str(), sizeof(cfg->video.src_mod));
	if (appSettings.uaConf.video.videoSource.mod == AudioModules::avformat)
	{
		strncpyz(cfg->video.src_dev, GetFullPath(appSettings.uaConf.video.videoSource.dev.c_str()).c_str(), sizeof(cfg->video.src_dev));
	}
	else
	{
		strncpyz(cfg->video.src_dev, appSettings.uaConf.video.videoSource.dev.c_str(), sizeof(cfg->video.src_dev));
	}
	strncpyz(cfg->video.disp_mod, appSettings.uaConf.video.videoDisplay.mod.c_str(), sizeof(cfg->video.disp_mod));
	strncpyz(cfg->video.disp_dev, appSettings.uaConf.video.videoDisplay.dev.c_str(), sizeof(cfg->video.disp_dev));
	cfg->video.width = appSettings.uaConf.video.width;
	cfg->video.height = appSettings.uaConf.video.height;
	cfg->video.bitrate = appSettings.uaConf.video.bitrate;
	cfg->video.fps = appSettings.uaConf.video.fps;
	cfg->video.selfview.enabled = appSettings.uaConf.video.selfview.enabled;
	cfg->video.selfview.pip = appSettings.uaConf.video.selfview.pip;
	cfg->video.dshow.skip_reading_back_media_format = appSettings.uaConf.video.dshow.skipReadingBackMediaFormat;
	if (avformat_set_rtsp_transport(appSettings.uaConf.video.rtspTransport.c_str()) != 0)
	{
		LOG("app_init: invalid video.rtspTransport setting ('%s'), ignoring\n", appSettings.uaConf.video.rtspTransport.c_str());
	}
#endif
	configure();

	/* Initialise User Agents */
	AnsiString uaName;
	if (appSettings.uaConf.customUserAgent == false) {
		uaName.sprintf("%s %s", Branding::appName.c_str(), GetFileVer(Application->ExeName).c_str());
	} else {
		uaName = appSettings.uaConf.userAgent.c_str();
    }

	sip_set_compact_headers(appSettings.uaConf.sip.compactHeadersRfc3261, appSettings.uaConf.sip.compactHeadersExt);

	err = ua_init(uaName.c_str(), true, true, true, appSettings.uaConf.noIpBind, false);
	if (err)
		return err;

	ua_log_messages(appSettings.uaConf.logMessages, appSettings.uaConf.logMessagesOnlyFirstLine);

	aubuf_debug_enable(appSettings.logging.logAubuf);

	uag_event_register(ua_event_handler, NULL);

	sipevent_reset_unsolicited_handlers();

	if (sipevent_register_unsolicited_handler("message-summary", unsolicited_mwi_handler)) {
		LOG("Failed to register unsolicited MWI handler!\n");
	}

	if (sipevent_register_unsolicited_handler("talk", unsolicited_event_talk_handler)) {
		LOG("Failed to register unsolicited MWI handler!\n");
	}

	if (paging_tx_register_handler(paging_tx_handler)) {
    	LOG("Failed to register paging TX handler!\n");
	}

	err = message_init(simple_message_recv_handler, simple_message_response_handler, NULL);
	if (err != 0) {
    	LOG("Failed to register handler for MESSAGE RX (err = %d)!\n", err);
	}

	recorder_init(recorder_state_handler);

	baresip_zrtp_init(zrtp_state_handler);

	presence_server_set_status_handler(presence_server_status_handler);

	return 0;
}


static int app_start(void)
{
	int n;
	struct pl modname;

	AnsiString dllPath;
	dllPath.sprintf("%s\\modules", Paths::GetProfileDir().c_str());
	struct pl plDllPath;
	pl_set_str(&plDllPath, dllPath.c_str());	
	LOG("Loading module dlls...\n");
	WIN32_FIND_DATA file;
	AnsiString asSrchPath = dllPath + "\\*.dll";
	HANDLE hFind = FindFirstFile(asSrchPath.c_str(), &file);
	int hasfiles = (hFind != INVALID_HANDLE_VALUE);

	while (hasfiles)
	{
		LOG("Loading %s\n", file.cFileName);
		AnsiString name = ExtractFileName(file.cFileName);
	#if 0
		AnsiString filename = /*dir + */ file.cFileName;
		if(VerifyDll(filename, &dllinfo) == E_OK)
		{
			AddDll(dllinfo);
		}
		else
		{
			LOG("Library %s not loaded\n", filename.c_str());
		}
	#endif		
		pl_set_str(&modname, name.c_str());
		load_module_dynamic(NULL, &plDllPath, &modname);
		hasfiles = FindNextFile(hFind, &file);
	}
	FindClose(hFind);

	app.n_uas = 0;
	uas.clear();
	uas.resize(appSettings.uaConf.accounts.size(), NULL);
	for (int i=0; i<appSettings.uaConf.accounts.size(); i++)
	{
		AnsiString addr;
		UaConf::Account &acc = appSettings.uaConf.accounts[i];
		if (!acc.enabled)
		{
			LOG("Account #%d is disabled\n", i);
			continue;
		}

		if (acc.display_name != "")
		{
			AnsiString escapedDisplayName = EscapeDisplayName(acc.display_name.c_str());
			addr.cat_printf("\"%s\" ", escapedDisplayName.c_str());
		}

		addr.cat_printf("<sip:%s@%s;transport=%s>;regint=%d", //;sipnat=outbound",
			acc.user.c_str(), acc.reg_server.c_str(),
			UaConf::Account::getTransportStr(acc.transport),
			acc.reg_expires
			);
		if (acc.auth_user != "")
		{
			addr.cat_printf(";auth_user=%s", acc.auth_user.c_str());
		}

		if (acc.stun_server != "")
		{
			addr.cat_printf(";medianat=stun;stunserver=stun:%s", acc.stun_server.c_str());
		}

		if (acc.outbound1 != "")
		{
			addr.cat_printf(";outbound1=\"sip:%s;transport=%s\"",
				acc.outbound1.c_str(), UaConf::Account::getTransportStr(acc.outbound1Transport));
		}
		/** \todo outbound2 not working? only single Route line in outgoing REGISTER
		*/
		if (acc.outbound2 != "")
		{
			addr.cat_printf(";outbound2=\"sip:%s;transport=%s\"",
				acc.outbound2.c_str(), UaConf::Account::getTransportStr(acc.outbound2Transport));
		}
		if (acc.answer_any != 0)
		{
			// "local account"
			addr.cat_printf(";answer_any=1");
		}
		addr.cat_printf(";dtmf_tx_format=%d", acc.dtmf_tx_format);
		addr.cat_printf(";ptime=%d", acc.ptime);

		if (acc.mediaenc != "")
		{
        	addr.cat_printf(";mediaenc=%s", acc.mediaenc.c_str());
		}

		{
			addr.cat_printf(";audio_codecs=");
			for (unsigned int i=0; i<acc.audio_codecs.size(); i++)
			{
				addr.cat_printf("%s", acc.audio_codecs[i].c_str());
				if (i < acc.audio_codecs.size() - 1)
				{
					addr.cat_printf(",");
				}
			}
		}

		{
			addr.cat_printf(";video_codecs=");
			for (unsigned int i=0; i<acc.video_codecs.size(); i++)
			{
				addr.cat_printf("%s", acc.video_codecs[i].c_str());
				if (i < acc.video_codecs.size() - 1)
				{
					addr.cat_printf(",");
				}
			}
		}

		pl pl_addr;
		pl_set_str(&pl_addr, addr.c_str());
		std::string cuser = acc.cuser;
		if (cuser.empty())
		{
			// interoperability: using user name as default contact user
			// instead of default, semi-random contact name based on memory address
			// (although this was valid this was problem for some operator)
			cuser = acc.user;
		}
		if (ua_add(&uas[i], &pl_addr, acc.pwd.c_str(), cuser.c_str()) == 0)
		{
			app.n_uas++;
		}
		else
		{
			DEBUG_WARNING("Failed to add account #%d\n", i); 
		}
	}
	if (!app.n_uas)
	{
		DEBUG_WARNING("No valid SIP account found - check your config\n");
		return ENOENT;
	}

	if (appSettings.uaConf.accounts.size() > 0)
	{
		for (int i=0; i<appSettings.uaConf.contacts.size(); i++) {
			UaConf::Contact contact = appSettings.uaConf.contacts[i];
			if (contact.user == "")
			{
				continue;
			}
			// account assigned to button; not existing / disabled account: first available
			struct ua *contactUa = ua_for_account(contact.accountId);
			int accountId = account_for_ua(contactUa);
			if (accountId != contact.accountId)
			{
				LOG("Contact %s: account #%d not available, using account #%d\n", contact.user.c_str(), contact.accountId + 1, accountId + 1);
			}
			if (accountId < 0)
			{
				accountId = 0;
			}
			const UaConf::Account &acc = appSettings.uaConf.accounts[accountId];
			AnsiString addr;
			if (contact.user.find("sip:") != std::string::npos)
			{
				addr.sprintf("<%s>", contact.user.c_str());
			}
			else
			{
				addr.sprintf("<sip:%s@%s;transport=%s>",
					contact.user.c_str(),
					acc.reg_server.c_str(),
					UaConf::Account::getTransportStr(acc.transport)
					);
			}
			if (contact.sub_dialog_info)
			{
				addr.cat_printf(";dlginfo=p2p;dlginfo_expires=%d", contact.sub_dialog_info_expires);
			}
			if (contact.sub_presence)
			{
				addr.cat_printf(";presence=p2p;presence_expires=%d", contact.sub_presence_expires);
			}
			pl pl_addr;
			pl_set_str(&pl_addr, addr.c_str());
			struct contact *c = NULL;
			if (contact_add(&c, &pl_addr, i, dialog_info_handler, presence_handler) == 0)
			{
				contact_set_ua(c, contactUa);
			}
		}
	}

	// contact list must be initialized here
	pl_set_str(&modname, "dialog-info");
	load_module2(NULL, &modname);

	// contact list must be initialized here
	pl_set_str(&modname, "presence");
	load_module2(NULL, &modname);

	n = list_count(aucodec_list());
	LOG("Populated %u audio codec%s\n", n, 1==n?"":"s");
	if (0 == n) {
		DEBUG_WARNING("No audio-codec modules loaded!\n");
	}

	if (audioCodecsAvailable == false) {
		struct le *le;
		for (le = aucodec_list()->head; le; le=le->next) {
			struct aucodec *ac = (struct aucodec*)le->data;
			AnsiString tmp;
			tmp.sprintf("%s/%d/%d", ac->name, ac->srate, ac->ch);
            audioCodecs.push_back(tmp);
		}
		audioCodecsAvailable = true;
	}

	n = list_count(aufilt_list());
	LOG("Populated %u audio filter%s\n", n, 1==n?"":"s");	

	if (videoCodecsAvailable == false) {
		struct le *le;
		for (le = vidcodec_list()->head; le; le=le->next) {
			struct vidcodec *vc = (struct vidcodec*)le->data;
			AnsiString tmp;
			if (vc->variant) {
				tmp.sprintf("%s/%s", vc->name, vc->variant);
			} else {
            	tmp = vc->name;
			}
			videoCodecs.push_back(tmp);
		}
		videoCodecsAvailable = true;
	}

	n = list_count(vidfilt_list());
	LOG("Populated %u video filter%s\n", n, 1==n?"":"s");

	return 0;
}


static void app_close(void)
{
    message_close();
	ua_close();
	uas.clear();
	mod_close();
	libre_close();

	/* Check for memory leaks */
    LOG("Checking for memory leaks...\n");
	tmr_debug();
	mem_debug();
}

/** Graceful stop waits for pending SIP transactions (e.g. final NOTIFY to unreachable subscribers
	of presence / dialog servers, unsubscribe to unreachable servers), which may take minutes: stop is forced after this time */
static const uint64_t GRACEFUL_STOP_TIMEOUT_MS = 5000;
static uint64_t gracefulStopStart = 0;
static bool forcedStopDone = false;

static void quit(int sig)
{
	if (!app.terminating) {
		gracefulStopStart = tmr_jiffies();
		forcedStopDone = false;
		/** \todo Closing dialog-info subscriber here shouldn't be necessary? */
		dialog_info_subscriber_close();
		/** \todo Closing presence subscriber here shouldn't be necessary? */
		presence_subscriber_close();
		/* Servers: subscriptions of other users have to be terminated now, otherwise they keep the SIP stack
		   alive until they expire (up to an hour) and restart / exit hangs */
		dialog_info_notifier_close();
		presence_notifier_close();
		ua_stop_all(false);
		app.terminating = true;
		return;
	}

	LOG("forced exit - signal %d\n", sig);

	ua_stop_all(true);
}


extern "C" void signal_handler(int sig)
{
	LOG("terminated by signal %d\n", sig);
	quit(sig);
}


extern "C" int stderr_handler(const char *p, size_t size, void *arg)
{
	(void)arg;

	if (1 != fwrite(p, size, 1, stderr))
		return ENOMEM;

	return 0;
}

/** Calls are closed by force before the user agent is restarted; UA thread only (the calls map and the paging
	transmitter belong to it; they must not be touched from the GUI thread) */
static void restart_cleanup(void)
{
	/** \todo ugly forced hangup */
	std::map<unsigned int, struct call*>::iterator iter;
	for (iter = calls.begin(); iter != calls.end(); ++iter)
	{
		UA_CB->ChangeCallState(iter->first, Callback::CALL_STATE_CLOSED, "", "", 0, -1, "", "", -1, "", "", "", "");
	}
	calls.clear();
	hangupAllStreams();
}

extern "C" void control_handler(void)
{
	if (app.terminating)
	{
		if (!forcedStopDone && tmr_jiffies() - gracefulStopStart > GRACEFUL_STOP_TIMEOUT_MS)
		{
			forcedStopDone = true;
			LOG("Stopping user agent takes too long (pending SIP transactions), forcing\n");
			ua_stop_all(true);
		}
		return;
	}
	else if (appQuit || appRestart)
	{
		//if (appQuit)
		//{
		//	app.terminating = true;
		//}
		// runs once: quit() sets app.terminating
		if (appRestart)
		{
			restart_cleanup();
		}
		else
		{
			hangupAllStreams();
		}
		quit(0);
	}
	
	int err = 0;
	Command cmd;
	if (UA->GetCommand(cmd))
	{
    	return;
	}

	struct call* cmdCall = findCall(cmd.callUid);
	if (cmd.callUid > 0 && cmd.type != Command::CALL && cmdCall == NULL)
	{
		LOG("Call %u not found (current call count = %u)\n", cmd.callUid, calls.size());
	}

	switch (cmd.type)
	{
	case Command::CALL: {
		struct call *newCall = NULL;
		err = ua_connect(ua_for_account(cmd.accountId), cmd.callUid, &newCall, NULL /*from*/,
			cmd.target.c_str(), NULL,
			cmd.video?VIDMODE_ON:VIDMODE_OFF, cmd.vidispParentHandle,
			cmd.extraHeaderLines.c_str());
		if (err)
		{
			DEBUG_WARNING("connect failed: %m\n", err);
			UA_CB->ChangeCallState(cmd.callUid, Callback::CALL_STATE_CLOSED, "", "", 0, -1, "", "", -1, "", "", "", "");
			// call was not added to calls map yet - no need to remove
		}
		else
		{
			calls[cmd.callUid] = newCall;
		}
		break;
	}
	case Command::ANSWER:
		if (cmd.callUid > 0 && cmdCall == NULL)
		{
			// call is gone (e.g. cancelled by the caller): ua_answer() without a call would answer another one
			DEBUG_WARNING("ANSWER: call %u not found, not answering\n", cmd.callUid);
			break;
		}
        DEBUG_INFO("Answering...\n");
		err = ua_answer(ua_for_call(cmdCall), cmdCall, cmd.audioMod.c_str(), cmd.audioDev.c_str(), cmd.video?VIDMODE_ON:VIDMODE_OFF, cmd.vidispParentHandle);
		if (err)
		{
        	DEBUG_WARNING("ua_answer failed: %m\n", err);
		}
		else
		{
        	DEBUG_INFO("Answered\n");
		}
		break;
	case Command::TRANSFER:
		if (cmdCall)
		{
			call_transfer(cmdCall, cmd.target.c_str());
		}
		break;
	case Command::TRANSFER_REPLACE: {
		if (cmdCall)
		{
			struct call* replaceCall = findCall(cmd.callReplaceUid);
			if (replaceCall)
			{
				call_replace_transfer(cmdCall, replaceCall);
			}
			else
			{
				DEBUG_WARNING("Call %u to replace not found\n", cmd.callReplaceUid);
			}
		}
		break;
	}
	case Command::CALL_START_AUDIO_EXTRA_SOURCE: {
		if (cmdCall)
		{
			call_start_audio_extra_source(cmdCall);
		}
		break;
	}
	case Command::SEND_DIGIT:
		if (cmdCall)
		{
			if (call_send_digit(cmdCall, cmd.key) == 0)
			{
				call_send_digit(cmdCall, 0x00);
			}
		}
		break;
	case Command::HOLD:
		if (cmdCall)
		{
			call_hold(cmdCall, cmd.bEnabled);
		}
		break;
	case Command::SIDETONE:
		if (cmdCall)
		{
			struct audio *audio = call_audio(cmdCall);
			int err = audio ? sidetone_set(audio, cmd.bEnabled, static_cast<unsigned int>(cmd.code)) : ENOENT;
			if (err)
				DEBUG_WARNING("SIDETONE: could not set sidetone for call (%m)\n", err);
		}
		break;
	case Command::VIDEO_RAW_DUMP_START: {
	#ifdef USE_VIDEO
		// audio-only call: nothing to dump, not an error
		if (!cmdCall || !call_video(cmdCall))
		{
			LOG("Video raw dump: call has no video stream, not started\n");
			break;
		}
		int err = VideoRawDump::Start(cmd.target, video_dec_state(call_video(cmdCall)), cmd.callUid,
			static_cast<VideoRawDumpFormat>(cmd.code));
		if (err)
			DEBUG_WARNING("VIDEO_RAW_DUMP_START: could not start (%m)\n", err);
	#else
		DEBUG_WARNING("VIDEO_RAW_DUMP_START: video is not enabled in this build\n");
	#endif
		break;
	}
	case Command::MUTE:
		if (cmdCall)
		{
			struct audio *audio = call_audio(cmdCall);
			if (audio)
				audio_mute(audio, cmd.bEnabled);
			else
				DEBUG_INFO("MUTE: no audio stream for call\n");
		}
		else if (findStream(cmd.callUid))
		{
			audio_mute(paging_audio(findStream(cmd.callUid)), cmd.bEnabled);
		}
		break;
	case Command::HANGUP:
		if (cmdCall)
		{
			reportRtpSummary(cmd.callUid, cmdCall);
			ua_hangup(ua_for_call(cmdCall), cmdCall, cmd.code, cmd.reason.c_str());
			UA_CB->ChangeCallState(cmd.callUid, Callback::CALL_STATE_CLOSED, "", "", 0, -1, "", "", -1, "", "", "", "");
			removeCall(cmd.callUid);
		}
		else if (findStream(cmd.callUid))
		{
			// CLOSED state is reported by paging_tx_handler
			paging_tx_hangup(findStream(cmd.callUid));
		}
		else if (cmd.callUid == 0)
		{
			// hangup without a call (uid 0) stops all paging transmissions
			hangupAllStreams();
		}
		break;
	case Command::SET_MSG_LOGGING:
		ua_log_messages(cmd.bEnabled, cmd.bParam);
		break;
	case Command::SET_AUBUF_LOGGING:
		aubuf_debug_enable(cmd.bEnabled);
		break;
	case Command::REREGISTER:
	case Command::UNREGISTER: {
		// accountId < 0: all accounts
		for (unsigned int i=0; i<uas.size(); i++) {
			struct ua* ua = uas[i];
			if (ua == NULL || (cmd.accountId >= 0 && cmd.accountId != (int)i))
				continue;
			if (cmd.type == Command::REREGISTER)
				err |= ua_reregister(ua);
			else
				ua_unregister(ua);
		}
		break;
	}
	case Command::RESUBSCRIBE: {
		presence_resubscribe();
		dialog_info_resubscribe();
		break;
	}
	case Command::START_RING: {
		if (cmdCall)
		{
			struct config * cfg = conf_config();
			//LOG("UaMain: START_RING\n");
			float *volume;
			if (calls.size() <= 1)
			{
				volume = &cfg->audio.ring_volume;
			}
			else
			{
				volume = &cfg->audio.ring_volume_multi;
			}
			(void)call_play_file(cmdCall, cfg->audio.ring_mod, cfg->audio.ring_dev, cmd.target.c_str(), volume, -1, cfg->audio.loop_ring_without_silence);
		}
		break;
	}
	case Command::PLAY_STOP: {
		if (cmdCall)
		{
			//LOG("UaMain: PLAY_STOP\n");
			call_play_stop(cmdCall);
		}
		break;
	}
	case Command::START_RING2: {
		struct ua* ua = ua_cur();
		struct config * cfg = conf_config();
		//LOG("UaMain: START_RING2\n");
		(void)ua_play_file2(ua, cfg->audio.ring_mod, cfg->audio.ring_dev, cmd.target.c_str(), &cfg->audio.ring_volume);
		break;
	}
	case Command::RECORD: {
		if (cmdCall) {
			struct recorder_st *rec = call_get_recorder(cmdCall);
			if (rec) {
				recorder_start(rec, call_get_uid(cmdCall), cmd.target.c_str(), cmd.channels,
					static_cast<enum recorder_side>(cmd.recSide),\
					static_cast<enum recorder_file_format>(cmd.recFileFormat),
					cmd.bitrate, cmd.bParam
				);
			}
		}
		break;
	}
	case Command::RECORD_PAUSE: {
		if (cmdCall) {
			struct recorder_st *rec = call_get_recorder(cmdCall);
			if (rec) {
				recorder_pause(rec);
			}
		}
		break;
	}
	case Command::PAGING_TX: {
		struct paging_tx *tx;
		int err;
		struct sa addr;
		uint16_t port = 4000;
		int pos = cmd.target.Pos(":");
		AnsiString addr_part = cmd.target;
		if (pos > 0)
		{
			AnsiString asPort = cmd.target.SubString(pos + 1, cmd.target.Length() - pos);
			port = StrToIntDef(asPort, port);
			addr_part = cmd.target.SubString(1, pos - 1);
		}
		else
		{
			DEBUG_WARNING("PAGING_TX: no target port is set in configuration (%s)\n", cmd.target.c_str());
			UA_CB->ChangeCallState(cmd.callUid, Callback::CALL_STATE_CLOSED, "", "", 0, -1, "", "", -1, "", "", "", "");
			UA_CB->ChangePagingTxState(cmd.callUid, Callback::PAGING_TX_ENDED);
			break;
		}
		//err = net_inet_pton(cmd.target.c_str(), &addr);
		err = sa_set_str(&addr, addr_part.c_str(), port);
		if (err)
		{
			DEBUG_WARNING("PAGING_TX: failed to convert target text (%s) to network address\n", cmd.target.c_str());
			UA_CB->ChangeCallState(cmd.callUid, Callback::CALL_STATE_CLOSED, "", "", 0, -1, "", "", -1, "", "", "", "");
			UA_CB->ChangePagingTxState(cmd.callUid, Callback::PAGING_TX_ENDED);
			break;
		}
		const char* forced_src_mod = NULL;
		const char* forced_src_dev = NULL;
		if (cmd.pagingTxWaveFile != "")
		{
			forced_src_mod = "aufile";
            forced_src_dev = cmd.pagingTxWaveFile.c_str();
		}
		err = paging_tx_alloc(&tx, conf_config(), &addr, forced_src_mod, forced_src_dev, cmd.pagingTxCodec.c_str(), cmd.pagingTxPtime, (void*)cmd.callUid);
		if (err)
		{
			DEBUG_WARNING("paging_tx_alloc failed (%m)\n", err);
			UA_CB->ChangeCallState(cmd.callUid, Callback::CALL_STATE_CLOSED, "", "", 0, -1, "", "", -1, "", "", "", "");
			UA_CB->ChangePagingTxState(cmd.callUid, Callback::PAGING_TX_ENDED);
			break;
		}
		err = paging_tx_start(tx);
		if (err)
		{
			DEBUG_WARNING("paging_tx_start failed (%m)\n", err);
			mem_deref(tx);
			UA_CB->ChangeCallState(cmd.callUid, Callback::CALL_STATE_CLOSED, "", "", 0, -1, "", "", -1, "", "", "", "");
			UA_CB->ChangePagingTxState(cmd.callUid, Callback::PAGING_TX_ENDED);
		}
		else
		{
			streams[cmd.callUid] = tx;
			softvol_meter_bind(paging_audio(tx), cmd.callUid);
			UA_CB->ChangeCallState(cmd.callUid, Callback::CALL_STATE_ESTABLISHED, "", "", 0, -1, "", "", -1, "", "", cmd.pagingTxCodec, "");
			UA_CB->ChangePagingTxState(cmd.callUid, Callback::PAGING_TX_STARTED);
		}
		break;
	}
	case Command::SWITCH_AUDIO_SOURCE: {
		struct audio* a = NULL;
		if (cmdCall)
		{
			a = call_audio(cmdCall);
		}
		else if (findStream(cmd.callUid))
		{
			a = paging_audio(findStream(cmd.callUid));
		}
		if (a)
		{
			err = audio_set_source(a, cmd.audioMod.c_str(), cmd.audioDev.c_str());
			if (err) {
				DEBUG_WARNING("failed to set audio source (%m)\n", err);
				break;
			}
        }
		break;
	}
	case Command::SWITCH_AUDIO_PLAYER: {
		if (cmdCall)
		{
			struct audio* a = call_audio(cmdCall);
			if (!a) {
				DEBUG_INFO("SWITCH_AUDIO_PLAYER: no audio stream for call\n");
				break;
			}
			err = audio_set_player(a, cmd.audioMod.c_str(), cmd.audioDev.c_str());
			if (err) {
				DEBUG_WARNING("failed to set audio output (%m)\n", err);
				break;
			}
		}
		break;
	}
	case Command::SWITCH_VIDEO_SOURCE: {
	#ifdef USE_VIDEO
		struct video* v = NULL;
		if (cmdCall)
		{
			v = call_video(cmdCall);
		}
		if (v)
		{
			err = video_set_source(v, cmd.videoMod.c_str(), cmd.videoDev.c_str());
			if (err) {
				DEBUG_WARNING("failed to set video source (%m)\n", err);
				break;
			}
		}
	#else
		DEBUG_WARNING("Switch video source: this build does not support video!\n");
	#endif
		break;
	}
	case Command::UPDATE_VOLUME: {
		struct config * cfg = conf_config();
		cfg->audio.softvol_tx = appSettings.uaConf.audioSoftVol.tx;
		cfg->audio.softvol_rx = appSettings.uaConf.audioSoftVol.rx;
		cfg->audio.alert_volume = appSettings.uaConf.audioCfgAlert.volume;
		cfg->audio.ring_volume = appSettings.uaConf.audioCfgRing.volume;
		cfg->audio.ring_volume_multi = appSettings.uaConf.audioCfgRing.volumeMulti;
		break;
	}
	case Command::SEND_CUSTOM_REQUEST: {
		DEBUG_INFO("SEND_CUSTOM_REQUEST, uid = %d, method = %s\n", cmd.requestId, cmd.method.c_str());
		err = sip_req_send(ua_for_account(cmd.accountId), cmd.method.c_str(), cmd.target.c_str(),
					custom_req_response_handler, reinterpret_cast<void*>(cmd.requestId),
					"%s", cmd.extraHeaderLines.c_str());
		if (err != 0) {
			DEBUG_WARNING("Failed send custom request (%m)\n", err);
			UA_CB->NotifyCustomRequestStatus(cmd.requestId, err, 0, "");
		}
		break;
	}
	case Command::SEND_CUSTOM_CALL_REQUEST: {
		if (cmdCall) {
			err = call_send_custom_request(cmdCall, cmd.method.c_str(), cmd.extraHeaderLines.c_str(),
						custom_req_response_handler, reinterpret_cast<void*>(cmd.requestId));
			if (err != 0) {
				DEBUG_WARNING("Failed to send custom call request (%m)\n", err);
				UA_CB->NotifyCustomRequestStatus(cmd.requestId, err, 0, "");
			}
		} else {
			UA_CB->NotifyCustomRequestStatus(cmd.requestId, ENOTCONN, 0, "");
		}
		break;
	}
	case Command::PUBLISH_PRESENCE: {
		// empty body = unpublish (Expires: 0); extra header lines carry SIP-If-Match
		AnsiString lines = "Event: presence\r\n";
		if (cmd.text.Length() > 0)
			lines += "Content-Type: application/pidf+xml\r\n";
		lines += "Expires: " + IntToStr(cmd.code) + "\r\n";
		lines += cmd.extraHeaderLines;
		lines += "Content-Length: " + IntToStr(cmd.text.Length()) + "\r\n\r\n";
		lines += cmd.text;
		// the AOR belongs to this account: never send it using another account's user agent and credentials
		struct ua *publishUa = ua_for_account_strict(cmd.accountId);
		if (!publishUa) {
			DEBUG_WARNING("PUBLISH to %s: user agent of account #%d not available\n", cmd.target.c_str(), cmd.accountId + 1);
			UaPublish::Reply(cmd.accountId, 0, "", 0);
			break;
		}
		err = sip_req_send(publishUa, "PUBLISH", cmd.target.c_str(),
			publish_response_handler, reinterpret_cast<void*>(cmd.accountId + 1), "%s", lines.c_str());
		if (err != 0) {
			DEBUG_WARNING("PUBLISH to %s failed (%m)\n", cmd.target.c_str(), err);
			// no response handler call will follow
			UaPublish::Reply(cmd.accountId, 0, "", 0);
		}
		// subscribers of our presence server get the same status
		presence_server_notify_changed(publishUa);
		break;
	}
	case Command::SEND_MESSAGE: {
		err = message_send(ua_for_account(cmd.accountId), cmd.target.c_str(), cmd.text.c_str(), (void*)cmd.requestId);
		DEBUG_INFO("Sending message to %s: status = %d\n", cmd.target.c_str(), err);
		if (err != 0) {
			// no response handler call will follow: the sender would wait for the status forever
			UA_CB->OnMessageStatus(cmd.requestId, err, 0, "");
		}
		break;
	}
	case Command::GENERATE_TONES: {
		if (cmdCall) {
			for (unsigned int i=0; i<ARRAY_SIZE(cmd.tones); i++) {
				const struct Command::Tone &tone = cmd.tones[i];
				if (tone.amplitude > 0.000001f)
				{
					call_start_tone(cmdCall, i, tone.amplitude, tone.frequency);
				}
				else
				{
					call_stop_tone(cmdCall, i);
				}
			}
		}
		break;
	}
	case Command::ZRTP_VERIFY_SAS: {
		baresip_zrtp_verify_sas(cmd.callUid, cmd.bParam);
		break;
	}
	case Command::CONFERENCE_START: {
		baresip_start_conference();
		break;
	}
	default:
		assert(!"Unhandled command type");
		break;
	}
}

static bool app_terminated = false;

__fastcall Worker::Worker(bool CreateSuspended)
	: TThread(CreateSuspended)
{
}
//---------------------------------------------------------------------------
void __fastcall Worker::Execute()
{
	int err;
    play_set_path((Paths::GetProfileDir() + "\\").c_str());
	do
	{
		appRestart = false;
		err = app_init();
		if (err) {
			DEBUG_WARNING("app_init failed (%m)\n", err);
   			UA_CB->ChangeAppState(Callback::APP_INIT_FAILED);
			goto out;
		}

		err = app_start();
		if (err) {
			DEBUG_WARNING("app_start failed (%m)\n", err);
			UA_CB->ChangeAppState(Callback::APP_START_FAILED);
			goto out;
		}

		UA_CB->ChangeAppState(Callback::APP_STARTED);

		/* Main loop */
		//while (!app.terminating) {
			err = re_main(signal_handler, control_handler);
		//}

	 out:
		app_close();
		list_flush(contact_list());		

		if (err) {
			DEBUG_WARNING("main exit with error (%m)\n", err);
			ua_stop_all(true);			
		} else {
			LOG("main exit w/o error, waiting for restart or termination\n");
		}
		while (!appRestart && !appQuit && !Terminated)
		{
			Sleep(10);
		}
		if (appRestart)
		{
			// restart requested while the user agent was not running (start failed, or it has already stopped)
			restart_cleanup();
		}
	} while (appRestart);
	//return err;
	app_terminated = true;
}
//---------------------------------------------------------------------------

int Ua::Start(void)
{
	thread = new Worker(false);
	thread->FreeOnTerminate = true;
	return 0;
}

void Ua::Restart(void)
{
	if (!thread)
	{
		// UA was not started (disabled in settings)
		return;
	}
	// the user agent thread closes the calls and the paging transmitter (see restart_cleanup)
	appRestart = true;
}

void Ua::Quit(void)
{
	if (!thread)
	{
		// UA was not started (disabled in settings): nothing to wait for
		return;
	}
	if (appQuit)
	{
    	return;
	}
	// the user agent thread hangs up the paging transmitter (see control_handler)
	appQuit = true;
	while (!app_terminated)
	{
		Sleep(10);
		Application->ProcessMessages();
	}
}

int Ua::GetAudioCodecList(std::vector<AnsiString> &codecs)
{
	if (audioCodecsAvailable == false)
	{
		return -1;
	}
	codecs = audioCodecs;
	return 0;
}

unsigned int Ua::GetAudioRxSignalLevel(void)
{
	int rxPeak = 0;
	float rxRms = 0;
	int txPeak = 0;
	float txRms = 0;
	if (!GetCallAudioLevels(Calls::GetCurrentCallUid(), rxPeak, rxRms, txPeak, txRms))
		return 0;
	return rxPeak;
}

bool Ua::GetCallAudioLevels(unsigned int callUid, int &rxPeak, float &rxRms, int &txPeak, float &txRms)
{
	if (appQuit)
	{
		// softvol module may already be torn down
		return false;
	}
	struct softvol_levels lv;
	if (!softvol_get_levels(callUid, &lv))
		return false;
	rxPeak = lv.rx_peak;
	rxRms = lv.rx_rms;
	txPeak = lv.tx_peak;
	txRms = lv.tx_rms;
	return true;
}

int Ua::GetVideoCodecList(std::vector<AnsiString> &codecs)
{
	if (videoCodecsAvailable == false)
	{
		return -1;
	}
	codecs = videoCodecs;
	return 0;
}

void UaSetSelfviewParentHandle(void *handle)
{
#ifdef USE_VIDEO
	video_set_selfview_parent_handle(handle);
#endif
}


