//---------------------------------------------------------------------------

#ifndef CallbackQueueH
#define CallbackQueueH
//---------------------------------------------------------------------------

#include "common/singleton.h"
#include "Callback.h"
#include <System.hpp>

class Callback;

class CallbackQueue: public CSingleton<CallbackQueue>
{
private:
	CallbackQueue();
	friend CSingleton<CallbackQueue>;
public:
	int GetCallback(Callback& cb);
	/** \param scode SIP code for closing call
	*/
	void ChangeCallState(unsigned int uid, Callback::ua_state_e state, AnsiString caller, AnsiString caller_name, int scode, int answer_after, AnsiString alert_info, AnsiString access_url, int access_url_mode, AnsiString pai_peer_uri, AnsiString pai_peer_name, AnsiString codec_name, AnsiString initial_rx_invite, int accountId = -1);
	void CallRtpSummary(unsigned int uid, const RtpSummary &rtp);
	void OnReinviteReceived(unsigned int uid, AnsiString caller, AnsiString caller_name, AnsiString pai_peer_uri, AnsiString pai_peer_name);
	void ChangeCallDtmfState(unsigned int uid, AnsiString dtmf, bool active);
	void ChangeRecorderState(unsigned int callUid, Callback::rec_state_e state);
	void ChangeEncryptionState(const Callback::Zrtp &state);
	void ChangeRegState(int acc_id, Callback::reg_state_e state, const char *prm);
	void ChangeAppState(Callback::app_state_e state);
	void ChangeDlgInfoState(int id, const struct dialog_data *ddata, unsigned int ddata_cnt);
	void ChangePresenceState(int id, int state, const char *note);
	void ChangeMwiState(int newMsg, int oldMsg, int accountId = 0);
	/** \brief Paging TX (stream) started / ended; callUid: uid of stream (call subtype) */
	void ChangePagingTxState(unsigned int callUid, Callback::paging_tx_state_e state);
	void NotifyEventTalk(void);
	void SetCallData(AnsiString initialRxInvite);
	void NotifyAudioError(int callUid, int errorCode, AnsiString text);
	void NotifyCustomRequestStatus(int requestUid, int requestError, int sipStatusCode, AnsiString requestReplyText);
	void OnMessageReceived(AnsiString caller, AnsiString contentType, AnsiString body, int accountId);
	void OnMessageStatus(int requestUid, int requestError, int sipStatusCode, AnsiString reason);
};

#define UA_CB CallbackQueue::Instance()

#endif
