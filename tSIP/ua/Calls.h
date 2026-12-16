//---------------------------------------------------------------------------

#ifndef CallsH
#define CallsH
//---------------------------------------------------------------------------

#include "Call.h"
#include <vector>
#include <map>

class TProgrammableButton;

namespace Calls
{
	/** \brief Plain call data, safe to copy (unlike Call owning e.g. timer) */
	struct CallInfo
	{
		unsigned int uid;
		bool incoming;
		int btnId;
		Callback::ua_state_e state;
		bool isStream;
	};

	Call* Alloc(void);
	Call* FindByUid(unsigned int uid);
	Call* FindByAutoAnswerTimer(const Extctrls::TTimer *tmr);
	void RemoveByUid(unsigned int uid);
	Call* GetCurrentCall(void);
	unsigned int GetCurrentCallUid(void);
	int SetCurrentCallUid(unsigned int uid);
	Call& GetPreviousCall(void);
	void SetPreviousCall(const Call &call);
	void Clear(void);
	std::vector<unsigned int> GetUids(void);
	std::vector<CallInfo> GetCallsInfo(void);
	/** \brief Number of all entries: calls and streams (Call::isStream) */
	unsigned int Count(void);
	/** \brief Number of calls (SIP), streams not included */
	unsigned int CountCalls(void);
	/** \brief Number of streams (paging TX) */
	unsigned int CountStreams(void);
	unsigned int CountIncoming(void);
	/** \brief Multi-call configuration (LINE buttons) */
	bool HasLineButtons(void);
	/** \brief After a call ended: resume the held call if it is the only one left and
		no call is active or ringing (more than one held call is left alone)
	*/
	void ResumeHeldCallIfNoActive(void);

	/** \return 0 on success
	*/
	int AssignLineButton(Call *call, bool outgoing, int &btnId);
	void OnLineButtonClick(int id, TProgrammableButton* btn);
	void OnButtonConfigChange(void);

	void SetHold(bool state);
};

#endif
