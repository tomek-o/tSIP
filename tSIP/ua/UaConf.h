//---------------------------------------------------------------------------

#ifndef UaConfH
#define UaConfH
//---------------------------------------------------------------------------

#include <string>
#include <vector>
#include <list>
#include <assert.h>
#include <mem.h>

#include "AudioModules.h"
#include "VideoModules.h"
#include "baresip_dialog_info_direction.h"

#include <stdint.h>

namespace Json
{
	class Value;
}

struct SettingsAppVersion;

class UaConf
{
public:
	struct Account
	{
		enum TRANSPORT_TYPE
		{
			TRANSPORT_UDP = 0,
			TRANSPORT_TCP,
			TRANSPORT_TLS,
			TRANSPORT_LIMITER
		};
		static const char* const getTransportStr(enum TRANSPORT_TYPE type) {
			switch (type)
			{
			case TRANSPORT_UDP:
				return "udp";
			case TRANSPORT_TCP:
				return "tcp";
			case TRANSPORT_TLS:
				return "tls";
			default:
				assert(!"Unhandled cfg transport type");
				return "???";
			}
		}
		enum TRANSPORT_TYPE transport;
		std::string reg_server;
		std::string user;
		std::string display_name;
		std::string auth_user;
		std::string pwd;
		std::string cuser;
		int reg_expires;
		bool answer_any;
		bool publish;		///< tSIP only: PUBLISH presence for this account (not passed to baresip)
		int dtmf_tx_format;
		std::vector<std::string> audio_codecs;
		std::vector<std::string> video_codecs;

		bool hide_reg_server;	// hide in settings and not store in settings file
		bool hide_user;
		bool hide_display_name;
		bool hide_auth_user;
		bool hide_pwd;
		bool hide_cuser;

        enum {
			MIN_PTIME = 1,
			DEF_PTIME = 20,
			MAX_PTIME = 200
        };
		int ptime;

		std::string stun_server;
		std::string outbound1;
		enum TRANSPORT_TYPE outbound1Transport;
		std::string outbound2;
		enum TRANSPORT_TYPE outbound2Transport;

		std::string mediaenc;

		bool enabled;			///< disabled account: no ua is allocated for it
		std::string name;		///< optional name displayed in GUI (e.g. "Office")

		/** Per-account auto answer / DND (AUTO_ANSWER_DND button with account assigned);
			if enabled, overrides global UaConf::autoAnswer for this account.
			Not compared in operator== (changing it does not require UA restart).
		*/
		bool autoAnswer;
		int autoAnswerCode;
		std::string autoAnswerReason;

		bool operator==(const Account& right) const {
			return (enabled == right.enabled &&
				name == right.name &&
				reg_server == right.reg_server &&
				user == right.user &&
				display_name == right.display_name &&
				auth_user == right.auth_user &&
				pwd == right.pwd &&
				cuser == right.cuser &&
				transport == right.transport &&
				reg_expires == right.reg_expires &&
				answer_any == right.answer_any &&
				dtmf_tx_format == right.dtmf_tx_format &&

				hide_reg_server == right.hide_reg_server &&
				hide_user == right.hide_user &&
				hide_display_name == right.hide_display_name &&
				hide_auth_user == right.hide_auth_user &&
				hide_pwd == right.hide_pwd &&
				hide_cuser == right.hide_cuser &&

				audio_codecs == right.audio_codecs &&
				video_codecs == right.video_codecs &&
				ptime == right.ptime &&
				stun_server == right.stun_server &&
				outbound1 == right.outbound1 &&
				outbound1Transport == right.outbound1Transport &&
				outbound2 == right.outbound2 &&
				outbound2Transport == right.outbound2Transport &&

				mediaenc == right.mediaenc
				);
		}
		bool operator!=(const Account& right) const {
			return !(*this == right);
		}
		Account():
			transport(TRANSPORT_UDP),
			reg_server("127.0.0.1:5060"),
			user("3001"),
			pwd("3001"),
			cuser(""),
			reg_expires(0),	// no registration in default configuration
			answer_any(false),
			publish(false),
			dtmf_tx_format(0),

			hide_reg_server(false),
			hide_user(false),
			hide_display_name(false),
			hide_auth_user(false),
			hide_pwd(false),
			hide_cuser(false),

			ptime(DEF_PTIME),

			outbound1Transport(TRANSPORT_UDP),
			outbound2Transport(TRANSPORT_UDP),

			mediaenc(""),
			enabled(true),
			autoAnswer(false),
			autoAnswerCode(200),
			autoAnswerReason("OK")
		{
			audio_codecs.push_back("PCMU/8000/1");
			audio_codecs.push_back("PCMA/8000/1");

			video_codecs.push_back("H264/packetization-mode=0");
			video_codecs.push_back("H264/packetization-mode=1");
			//video_codecs.push_back("H263");
			video_codecs.push_back("MP4V-ES");
		}

		bool isAnySettingHidden(void) const {
			return
				hide_reg_server ||
				hide_user ||
				hide_auth_user ||
				hide_pwd ||
				hide_cuser;
		}
	};
	enum { MAX_ACCOUNTS = 16 };
	std::vector<Account> accounts;

	enum { CONTACTS_CNT = 10 };
	struct Contact {
		std::string description;
		std::string user;
		int accountId;		///< account used for subscription
		bool sub_dialog_info;
		int sub_dialog_info_expires;
		bool sub_presence;
		int sub_presence_expires;
		std::list<int> btnIds;

		/// not actual configuration - current state
		int dialog_info_state;
		enum dialog_info_direction direction;
		std::string remoteIdentity;
		std::string remoteIdentityDisplay;

		bool operator==(const Contact& right) const {
			return (
				description == right.description &&
				user == right.user &&
				accountId == right.accountId &&
				sub_dialog_info == right.sub_dialog_info &&
				sub_dialog_info_expires == right.sub_dialog_info_expires &&
				sub_presence == right.sub_presence &&
				sub_presence_expires == right.sub_presence_expires
				);
		}
		bool operator!=(const Contact& right) const {
			return !(*this == right);
		}
		Contact():
			accountId(0),
			sub_dialog_info(false),
			sub_dialog_info_expires(600),
			sub_presence(false),
			sub_presence_expires(600),
			dialog_info_state(-1),
			direction(DIALOG_INFO_DIR_UNKNOWN)
		{
		}
	};
	std::vector<Contact> contacts;

	bool logMessages;
	bool logMessagesOnlyFirstLine;

	struct AudioCfg {
		std::string mod;       	/**< Audio source module            */
		std::string dev;		/**< Audio source device            */
		std::string wavefile;
		float volume;
		float volumeMulti;		/**< Volume used for ring if there is > 1 call */
		AudioCfg(void):
			mod(AudioModules::winwave2),
			volume(1.0f),
			volumeMulti(0.25f)
		{
		}
		bool operator==(const AudioCfg& right) const;
		bool operator!=(const AudioCfg& right) const {
			return !(*this == right);
		}
	} audioCfgSrc, audioCfgPlay, audioCfgAlert, audioCfgRing, audioCfgPlayIntercom;

	bool startAudioSourceAtCallStart;	// start audio source at the very beginning of the call (fighting with some delay on BT devices) 

	struct AudioPortaudio {
		double inSuggestedLatency;
		double outSuggestedLatency;
		AudioPortaudio(void):
			inSuggestedLatency(0.1),
			outSuggestedLatency(0.1)
		{}
		bool operator==(const AudioPortaudio& right) const;
		bool operator!=(const AudioPortaudio& right) const {
        	return !(*this == right);
		}
	} audioPortaudio;

	struct AudioSoftVol {
		unsigned int tx;
		unsigned int rx;
		AudioSoftVol(void):
			tx(128),
			rx(128)
		{}
	} audioSoftVol;

	struct AudioAgc {
		bool enabled;		/**< on/off switch */
		unsigned int target;/**< amplitude that AGC should regulate to */
		double maxGain;		/**< maximum allowed gain */
		double attackRate;	/**<  */
		double releaseRate;
		AudioAgc (void):
			enabled(false),
			target(20000),	/**< of 32767 */
			maxGain(6.0),
			attackRate(0.01),
			releaseRate(0.01)
		{}
		bool operator==(const AudioAgc& right) const;
		bool operator!=(const AudioAgc& right) const {
			return !(*this == right);
		}
	} audioAgcRx;

	struct AudioGate {
		bool enabled;					/**< on/off */
		unsigned int closeThreshold;	/**< raw sample value */
		unsigned int holdMs;			/**< how long gate should be opened if signal is below close threshold */
		unsigned int attackMs;			/**< time to gate fully open (gain 0 -> 1 transition) in ms */
		unsigned int releaseMs;			/**< time to gete fully closed (gain 1 -> 0 transition) in ms */
		AudioGate (void):
			enabled(false),
			closeThreshold(1000),		/**< of 32767 */
			holdMs(1000),
			attackMs(50),
			releaseMs(1000)
		{}
		bool operator==(const AudioGate& right) const;
		bool operator!=(const AudioGate& right) const {
			return !(*this == right);
		}
	} audioGateTx;

	bool loopRingWithoutSilence;	

	struct RecordingCfg {
		bool enabled;
		enum RecDir {
			RecDirRelative = 0,
			RecDirCustom,
			
			RecDirLimiter
		} recDir;
		std::string customRecDir;
		enum { CHANNELS_MIN = 1, CHANNELS_MAX = 2 };
		unsigned int channels;
		unsigned int side;				///< which party to record in single channel mode, \sa baresip.h: enum recorder_side; 0 = both parties mixed
		unsigned int fileFormat;		///< \sa baresip_recorder.h
		unsigned int bitrate;
		enum RecStart {
			RecStartManual = 0,			///< start recording manually, e.g. using Lua API
			RecStartCallConfirmed,		///< recording starts on call confirmed
			RecStartCallEarly,			///< recording starts on call early media (SIP/183)

			RecStartLimiter
		} recStart;
		bool noNumberB64Encoding;		///< do not encode number/URI with filesystem-safe base64
		bool videoRawRemote;			///< also record received video of call when audio recording starts
		unsigned int videoFormat;		///< video file format, VideoRawDumpFormat: 0 = H.264 raw (.h264), 1 = MP4 (.mp4)
		bool opusForceStereo;			///< Opus, stereo: keep 2 channels also at low bitrates (libopus otherwise mixes to mono below about 30 kbit/s)
		RecordingCfg(void):
			enabled(false),
			recDir(RecDirRelative),
			channels(1),
			side(0),
			fileFormat(0),
			bitrate(64000),
			recStart(RecStartCallConfirmed),
			noNumberB64Encoding(false),
			videoRawRemote(false),
			videoFormat(0),
			opusForceStereo(false)
		{}
		/*	fileFormat/bitrate deliberately not compared: this gates UA restart and
			both are read when a recording starts (FormMain.cpp, UA->Record(...)).
		*/
		bool operator==(const RecordingCfg& right) const {
			return enabled == right.enabled &&
				recDir == right.recDir &&
				customRecDir == right.customRecDir &&
				channels == right.channels &&
				side == right.side &&
				recStart == right.recStart &&
				noNumberB64Encoding == right.noNumberB64Encoding &&
				videoRawRemote == right.videoRawRemote &&
				videoFormat == right.videoFormat &&
				opusForceStereo == right.opusForceStereo
				;
		}
		bool operator!=(const RecordingCfg& right) const {
			return !(*this == right);
		}
	} recording;

	struct AudioPreproc {
		bool enabled;
		bool denoiseEnabled;
		bool agcEnabled;
		bool vadEnabled;
		bool dereverbEnabled;
		int agcLevel;
		enum { AGC_LEVEL_DEFAULT = 8000 };
		AudioPreproc(void):
			enabled(false),
			denoiseEnabled(true),
			agcEnabled(false),
			vadEnabled(false),
			dereverbEnabled(false),
			agcLevel(AGC_LEVEL_DEFAULT)
		{
		}
		bool operator==(const AudioPreproc& right) const {
			return enabled == right.enabled &&
				denoiseEnabled == right.denoiseEnabled &&
				agcEnabled == right.agcEnabled &&
				vadEnabled == right.vadEnabled &&
				dereverbEnabled == right.dereverbEnabled &&
				agcLevel == right.agcLevel
				;
		}
		bool operator!=(const AudioPreproc& right) const {
			return !(*this == right);
		}
	} audioPreprocTx;

	enum Aec {
		AEC_NONE = 0,
		AEC_SPEEX,
		AEC_WEBRTC,
		AEC_LIMIT
	} aec;

	struct WebrtcAec {
		int msInSndCardBuf;
		int skew;
		bool operator==(const UaConf::WebrtcAec& right) const {
			if (msInSndCardBuf == right.msInSndCardBuf &&
				skew == right.skew)
				return true;
			return false;
		}
		bool operator!=(const UaConf::WebrtcAec& right) const {
			return !(*this == right);
		}
		WebrtcAec(void):
			msInSndCardBuf(120),
			skew(0)
		{
		}
	} webrtcAec;

	struct Opus {
		bool stereo;
		bool spropStereo;

		bool setBitrate;
		uint32_t bitrate;

		bool setSamplerate;
		uint32_t samplerate;

		bool setCbr;
		bool cbr;

		bool setInbandFec;
		bool inbandFec;

		bool setDtx;
		bool dtx;

		bool mirror;
		uint32_t complexity;

		bool setApplication;
		int application;

		bool setPacketLoss;
		uint32_t packetLoss;

		bool operator==(const UaConf::Opus& right) const {
			if (
				stereo == right.stereo &&
				spropStereo == right.spropStereo &&
				setBitrate == right.setBitrate &&
				bitrate == right.bitrate &&
				setSamplerate == right.setSamplerate &&
				samplerate == right.samplerate &&
				setCbr == right.setCbr &&
				cbr == right.cbr &&
				setInbandFec == right.setInbandFec &&
				inbandFec == right.inbandFec &&
				setDtx == right.setDtx &&
				dtx == right.dtx &&
				mirror == right.mirror &&
				complexity == right.complexity &&
				setApplication == right.setApplication &&
				application == right.application &&
				setPacketLoss == right.setPacketLoss &&
				packetLoss == right.packetLoss
				)
				return true;
			return false;
		}
		bool operator!=(const UaConf::Opus& right) const {
			return !(*this == right);
		}
		Opus(void):
			stereo(true),
			spropStereo(true),
			setBitrate(false),
			bitrate(64000),
			setSamplerate(false),
			samplerate(48000),
			setCbr(false),
			cbr(false),
			setInbandFec(false),
			inbandFec(false),
			setDtx(false),
			dtx(false),
			mirror(false),
			complexity(10),
			setApplication(false),
			application(0),
			setPacketLoss(false),
			packetLoss(10)
		{
		}
	} opus;

	struct Zrtp {
		bool startParallel;
		Zrtp(void):
			startParallel(true)
		{}
		bool operator==(const Zrtp& right) const {
			if (
				startParallel == right.startParallel
				)
			{
				return true;
			}
			return false;
		}
		bool operator!=(const Zrtp& right) const {
			return !(*this == right);
		}
	} zrtp;

	struct Tls {
		std::string certificate;
		std::string caFile;
		bool useWindowsRootCaStore;
		bool verifyServer;
		Tls(void):
			useWindowsRootCaStore(true),
			verifyServer(true)
		{}
		bool operator==(const Tls& right) const {
			return (
				certificate == right.certificate &&
				caFile == right.caFile &&
				useWindowsRootCaStore == right.useWindowsRootCaStore &&
				verifyServer == right.verifyServer
			);
		}
		bool operator!=(const Tls& right) const {
			return !(*this == right);
		}
	} tls;

	std::string netLocal;
	std::string netIfName;	///< baresip config_net.ifname
	bool noIpBind;

	/** \brief Global SIP protocol options */
	struct Sip {
		bool compactHeadersRfc3261;	///< use compact header names (RFC 3261 7.3.3) in outgoing messages
		bool disableUserAgent;	///< do not start SIP user agent (no accounts, registration, calls); application works as button panel for scripts and plugins; restart required
		bool compactHeadersExt;	///< use compact names also for extension headers (Event, Allow-Events, Refer-To, Referred-By, Session-Expires); only with compactHeadersRfc3261
		/** \name Servers for SIP event packages: other users (or phones) subscribe to our presence / call state;
			useful in peer-to-peer mode and when PBX or provider does not provide these functions (or provides them partially, e.g. without remote identity) */
		///@{
		bool presenceServer;		///< accept SUBSCRIBE for presence (RFC 3856)
		bool dialogServer;		///< accept SUBSCRIBE for dialog (RFC 4235, BLF)
		int dialogIdentity;		///< remote identity in dialog-info: 0 = none, 1 = SIP URI, 2 = SIP URI and display name, 3 = P-Asserted-Identity if available (else as 2)
		std::string subscribeAllowFrom;	///< allowed source addresses of SUBSCRIBE: "lan" (private networks), "registrar" (our SIP server), "any", addresses and a.b.c.d/n networks separated with ; , or space
		///@}
		Sip(void):
			compactHeadersRfc3261(false),
			compactHeadersExt(false),
			disableUserAgent(false),
			presenceServer(false),
			dialogServer(false),
			dialogIdentity(2),
			subscribeAllowFrom("lan")
		{}
		bool operator==(const Sip& right) const {
			return (
				compactHeadersRfc3261 == right.compactHeadersRfc3261 &&
				compactHeadersExt == right.compactHeadersExt &&
				disableUserAgent == right.disableUserAgent &&
				presenceServer == right.presenceServer &&
				dialogServer == right.dialogServer &&
				dialogIdentity == right.dialogIdentity &&
				subscribeAllowFrom == right.subscribeAllowFrom
			);
		}
		bool operator!=(const Sip& right) const {
			return !(*this == right);
		}
	} sip;

	struct Avt {
		unsigned int portMin;
		unsigned int portMax;
		unsigned int jbufDelayMin;
		unsigned int jbufDelayMax;
		unsigned int rtpTimeout;
		enum { DEF_PORT_MIN = 1024 };
		enum { DEF_PORT_MAX = 49152 };
		enum { DEF_JBUF_DELAY_MIN = 5 };
		enum { DEF_JBUF_DELAY_MAX = 10 };
		enum { JBUF_DELAY_CFG_LIMIT = 1000 };
		enum { DEF_RTP_TIMEOUT = 300 };
		Avt(void):
			portMin(DEF_PORT_MIN),
			portMax(DEF_PORT_MAX),
			jbufDelayMin(DEF_JBUF_DELAY_MIN),
			jbufDelayMax(DEF_JBUF_DELAY_MAX),
			rtpTimeout(DEF_RTP_TIMEOUT)
		{
		}
		int ValidatePorts(void) {
			if (portMax - portMin < 2 || portMin == 0 || portMax > 65535) {
				portMin = DEF_PORT_MIN;
				portMax = DEF_PORT_MAX;
				return -1;
			}
			return 0;
		}
		int ValidateJbufDelay(void) {
			if (jbufDelayMin > JBUF_DELAY_CFG_LIMIT || jbufDelayMax > JBUF_DELAY_CFG_LIMIT ||
				jbufDelayMin >= jbufDelayMax) {
				jbufDelayMin = DEF_JBUF_DELAY_MIN;
				jbufDelayMax = DEF_JBUF_DELAY_MAX;
				return -1;
			}
			return 0;
		}
		int ValidateRtpTimeout(void) {
			if (rtpTimeout > 36000) {
				rtpTimeout = DEF_RTP_TIMEOUT;
				return -1;
			}
			return 0;
        }
		int Validate(void) {
			int ret = 0;
			ret += ValidatePorts();
			ret += ValidateJbufDelay();
			ret += ValidateRtpTimeout();
			return ret;
		}
		bool operator==(const UaConf::Avt& right) const {
			if (portMin == right.portMin &&
				portMax == right.portMax &&
				jbufDelayMin == right.jbufDelayMin &&
				jbufDelayMax == right.jbufDelayMax &&
				rtpTimeout == right.rtpTimeout
				)
			{
				return true;
			}
			return false;
		}
		bool operator!=(const UaConf::Avt& right) const {
			return !(*this == right);
		}
	} avt;	// audio/video transport

	struct Messages {
		bool enabled;
		int replyCode;
		std::string replyReason;
		bool doNotReply;
		bool historyEnabled;
		Messages(void):
			enabled(true),
			replyCode(200),
			replyReason("OK"),
			doNotReply(false),
			historyEnabled(true)
		{}
		bool operator==(const UaConf::Messages& right) const {
			if (
                enabled == right.enabled &&
				replyCode == right.replyCode &&
				replyReason == right.replyReason &&
                doNotReply == right.doNotReply &&
                historyEnabled == right.historyEnabled
				)
			{
				return true;
			}
			return false;
		}
		bool operator!=(const UaConf::Messages& right) const {
        	return !(*this == right);
		}
	} messages;

	bool autoAnswer;
	/// last presence note published with PUBLISH (restored on restart)
	std::string publishNote;
	/// last published status (true: open) and ids of the accounts it was published to: published again after restart
	bool publishOpen;
	std::vector<int> publishAccounts;
	int autoAnswerCode;
	std::string autoAnswerReason;
	unsigned int autoAnswerDelayMin;
	unsigned int autoAnswerDelayMax;

	bool autoAnswerCallInfo;	///< auto-answer when Call-Info with answer-after is present in incoming INVITE
	unsigned int autoAnswerCallInfoDelayMin;	///< minimum delay when auto answering intercom/paging calls [ms]

	unsigned int incomingCallLocalTimeout;

	bool answerOnEventTalk;		///< answer when NOTIFY with "Event: talk" is received (CRM integration through asterisk AMI)

	bool handleOodRefer;		///< handle incoming out-of-dialog refer

	bool customUserAgent;
	std::string userAgent;

	struct Video {
		struct Device {
			std::string mod;       	/**< module */
			std::string dev;		/**< device */
			Device(void)
			{
			}
			bool operator==(const Device& right) const {
				if (
					mod != right.mod ||
					dev != right.dev
				) {
                	return false;
				}
				return true;
			}
			bool operator!=(const Device& right) const {
				return !(*this == right);
			}
		} videoSource, videoDisplay;

		unsigned int width, height;
		unsigned int bitrate;
		unsigned int fps;

		std::string rtspTransport;	///< force RTSP transport for avformat video/audio sources; one of "", "tcp", "udp", "udp_multicast", "http", "https" ("" = library default)

		struct Selfview {
			bool enabled;
			bool pip;
			/// display parent of the selfview window when pip is off: 0 = separate window, 1 = programmable button
			int displayParentType;
			int displayParentId;
			Selfview(void):
				enabled(true),
				pip(true),
				displayParentType(0),
				displayParentId(0)
			{}
			bool operator==(const Selfview& right) const {
				return (
					enabled == right.enabled &&
					pip == right.pip &&
					displayParentType == right.displayParentType &&
					displayParentId == right.displayParentId
				);
			}
			bool operator!=(const Selfview& right) const {
				return !(*this == right);
			}
		} selfview;

		struct Dshow {
			bool skipReadingBackMediaFormat;
			Dshow(void):
				skipReadingBackMediaFormat(false)
			{}
			bool operator==(const Dshow& right) const {
				return (
                	skipReadingBackMediaFormat == right.skipReadingBackMediaFormat
				);
			}
			bool operator!=(const Dshow& right) const {
            	return !(*this == right);
			}
		} dshow;

		Video(void):
			width(640),
			height(480),
			bitrate(512000),
			fps(25)
		{
			videoSource.mod = VideoModules::dshow;
			videoDisplay.mod = VideoModules::sdl;
		}

		bool operator==(const Video& right) const {
			return (
				videoSource == right.videoSource &&
				videoDisplay == right.videoDisplay &&
				width == right.width &&
				height == right.height &&
				bitrate == right.bitrate &&
				fps == right.fps &&
				rtspTransport == right.rtspTransport &&
				selfview == right.selfview &&
				dshow == right.dshow
			);
		}
		bool operator!=(const Video& right) const {
			return !(*this == right);
		}
	} video;

	UaConf():
		logMessages(false),
		logMessagesOnlyFirstLine(false),
		startAudioSourceAtCallStart(false),
		loopRingWithoutSilence(false),
		aec(AEC_NONE),
		noIpBind(false),
		autoAnswer(false),
		publishOpen(true),
		autoAnswerCode(200),
		autoAnswerReason("OK"),
		autoAnswerDelayMin(0),
		autoAnswerDelayMax(0),
		autoAnswerCallInfo(false),
		autoAnswerCallInfoDelayMin(0),
		incomingCallLocalTimeout(120),
		answerOnEventTalk(false),
		handleOodRefer(false),
		customUserAgent(false)
	{
		contacts.resize(CONTACTS_CNT);
	}

	bool operator==(const UaConf& right) const {
		if (loopRingWithoutSilence != right.loopRingWithoutSilence)
			return false;
		if (accounts.size() != right.accounts.size())
			return false;
		for (int i=0; i<accounts.size(); i++)
		{
			if (accounts[i] != right.accounts[i])
			{
				return false;
			}
		}
		if (contacts.size() != right.contacts.size())
			return false;
		for (int i=0; i<contacts.size(); i++)
		{
			if (contacts[i] != right.contacts[i])
			{
				return false;
			}
		}
	#if 1
		if (audioCfgSrc != right.audioCfgSrc)
			return false;
		if (audioCfgPlay != right.audioCfgPlay)
			return false;
		if (audioCfgAlert != right.audioCfgAlert)
			return false;
		if (audioCfgRing != right.audioCfgRing)
			return false;
	#endif
		if (startAudioSourceAtCallStart != right.startAudioSourceAtCallStart)
			return false;
		if (recording != right.recording)
			return false;
		if (audioAgcRx != right.audioAgcRx)
			return false;
		if (audioGateTx != right.audioGateTx)
			return false;
		if (audioPortaudio != right.audioPortaudio)
			return false;
		if (audioPreprocTx != right.audioPreprocTx)
			return false;
		if (aec != right.aec)
			return false;
		if (webrtcAec != right.webrtcAec)
			return false;
		if (opus != right.opus)
			return false;
		if (zrtp != right.zrtp)
			return false;
		if (tls != right.tls)
			return false;
		if (netLocal != right.netLocal)
			return false;
		if (netIfName != right.netIfName)
			return false;
		if (noIpBind != right.noIpBind)
			return false;
		if (sip != right.sip)
			return false;
		if (avt != right.avt)
			return false;
		if (messages != right.messages)
			return false;
		if (incomingCallLocalTimeout != right.incomingCallLocalTimeout)
			return false;
		if (customUserAgent != right.customUserAgent)
			return false;
		if (customUserAgent == true && (userAgent != right.userAgent))
			return false;
		if (video != right.video)
			return false;
		return true;
	}
	bool operator!=(const UaConf& right) const {
		return !(*this == right);
	}

	void fromJson(const Json::Value& uaConfJson, const struct SettingsAppVersion& settingsAppVersion);
	void toJson(Json::Value& uaConfJson) const;
};

#endif
