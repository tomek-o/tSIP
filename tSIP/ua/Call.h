//---------------------------------------------------------------------------

#ifndef CallH
#define CallH
//---------------------------------------------------------------------------

#include "Recorder.h"
#include "Callback.h"

#include <System.hpp>
#include <deque>

namespace Extctrls
{
	class TTimer;
}

struct Call
{
	enum { INVALID_UID = 0 };

	unsigned int uid;
	/** \brief Call subtype: RTP stream (paging TX, unicast / multicast) - no SIP dialog;
		uri = target ("address:port"), peerName = source (WAV file name, empty: default audio source);
		can be selected (LINE button), hung up, muted, audio source can be changed;
		SIP related functions (answer, hold, transfer, DTMF, recording...) skip it;
		added to call history with History::Entry::stream set (not used for redial)
	*/
	bool isStream;
	AnsiString streamFile;		///< full path of WAV file, empty = default audio source
	AnsiString streamCodec;
	int accountId;		///< account (index in settings) used by call
	bool incoming;
	bool progress;	// early media
	bool connected;
	bool disconnecting;		///< set to true if softphone is disconnecting (not 2nd party)
	AnsiString uri;
	AnsiString initialTarget;	///< used by ORIGINATE, otherwise same as uri
	AnsiString peerName;	///< = display name
	AnsiString accessUrl;
	int accessUrlMode;
	AnsiString initialRxInvite;
	TDateTime timestamp;
	TDateTime timeTalkStart;
private:
	Callback::ua_state_e state;
public:
	void SetState(Callback::ua_state_e state);
	void SetInitialState(Callback::ua_state_e state);
	Callback::ua_state_e GetState(void) const {
		return state;
	}
	void ShowOnLineButton(void) const;
	int lastScode;			///< last SIP code (on disconnected)
	AnsiString lastReplyLine;
	AnsiString recordFile;
	bool recording;
	std::deque<char> dtmfRxQueue;
	AnsiString paiPeerUri;
	AnsiString paiPeerName;
	/** \brief Name for peer URI resolved by plugin (name provider, plugin interface v2), ANSI;
		highest priority answer is kept */
	AnsiString resolvedName;
	AnsiString resolvedNameSource;	///< name of the provider
	int resolvedNamePriority;		///< priority of the provider (phonebook = 100, SIP display name = 0)
	AnsiString codecName;
	RtpSummary rtpSummary;	///< RTP statistics (received just before call is closed)
	void* displayParentHandle;
	unsigned int audioErrorCount;
	/** \brief Extra header lines for outgoing INVITE of this call (added after header lines
		from settings); "Name: value" lines separated with CRLF; set by plugin (Call method) or
		by Lua (SetCallExtraHeaderLines, e.g. in "on making call" script) */
	AnsiString extraHeaderLines;
	/** \brief Do not disconnect call at end of audio file regardless of settings -
		file played on request (e.g. plugin PlayAudioFile), requester decides what next */
	bool keepCallAtAudioFileEnd;
	int btnId;
	bool hold;
	bool holdAuto;					///< hold was set automatically when switching calls (not by user, script or plugin)
	bool mute;
	AnsiString dialString;
	AnsiString sipReason;

	/** \note Owned (deleted in destructor) - copies of Call must not keep it,
		use Calls::GetCallsInfo() for snapshots of call list */
	Extctrls::TTimer *tmrAutoAnswer;
	int autoAnswerCode;
	AnsiString autoAnswerReason;
	bool autoAnswerIntercom;

	Recorder recorder;

	struct Zrtp {
		int sessionId;
		bool active;
		AnsiString sas;
		AnsiString cipher;
		bool verified;
		Zrtp(void):
			sessionId(-1),
			active(false),
			verified(false)
		{}
	} zrtp;

	Call(void):
		uid(0),
		isStream(false),
		accountId(0),
		incoming(false),
		progress(false),
		connected(false),
		disconnecting(false),
		accessUrlMode(0),
		state(Callback::CALL_STATE_CLOSED),
		lastScode(0),
		recording(false),
		displayParentHandle(NULL),
		resolvedNamePriority(0),
		audioErrorCount(0),
		keepCallAtAudioFileEnd(false),
		btnId(-1),
		hold(false),
		holdAuto(false),
		mute(false),
		sidetone(false),
		sidetoneLevel(50),
		tmrAutoAnswer(NULL),
		autoAnswerCode(200),
		autoAnswerIntercom(false)
	{}
	~Call(void);
	void reset(void);

	/** \param automatic hold caused by switching calls: such call may be resumed automatically when the other call ends */
	void setHold(bool state, bool automatic = false);
	void setMute(bool state);
	bool sidetone;					///< transmitted audio mixed into local playback
	unsigned int sidetoneLevel;		///< percent of transmitted audio level
	/** \brief Enable/disable sidetone; works only if call has audio (connected or early media)
		\return actual state */
	bool setSidetone(bool state, unsigned int level);
	AnsiString getPeerUri(void) const;
	AnsiString getPeerName(void) const;
	/** \brief Name without phonebook: resolved name (name provider) or SIP display name,
		whichever has higher priority (SIP display name = 0, empty one is skipped) */
	AnsiString getPeerNameOrResolved(void) const;
	AnsiString getStateName(void) const;
	AnsiString getStateDescription(void) const;
	AnsiString getStateTranslatedName(void) const;
	AnsiString getStateTranslatedDescription(void) const;
};

#endif
