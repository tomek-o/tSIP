//---------------------------------------------------------------------------
#pragma hdrstop

#include "Calls.h"
#include "buttons/ProgrammableButtons.h"
#include "buttons/ProgrammableButton.h"
#include "Globals.h"
#include "Settings.h"
#include "ControlQueue.h"
#include "common/Mutex.h"
#include "common/ScopedLock.h"
#include "Log.h"
#include <map>
#include <set>

//---------------------------------------------------------------------------

#pragma package(smart_init)

namespace {
	/** \note Call UID = 0 is reserved/invalid/not used */
	unsigned int nextUid = Call::INVALID_UID + 1;
	std::map<unsigned int, Call> entries;
	Mutex mutex;

	Call previousCall;

	std::set<unsigned int> lineButtonIds;

	Call* FindCallFromLineButton(unsigned int btnId)
	{
		for (std::map<unsigned int, Call>::iterator iter = entries.begin(); iter != entries.end(); ++iter)
		{
			Call &call = iter->second;
			if (call.btnId == btnId)
				return &call;
		}
		return NULL;
	}

	unsigned int currentCallUid = Call::INVALID_UID;
}

Call* Calls::Alloc(void)
{
	ScopedLock<Mutex> lock(mutex);
	Call newCall;
	bool colliding = false;
	do
	{
		newCall.uid = nextUid;
		nextUid++;
		if (nextUid == Call::INVALID_UID)
		{
			nextUid = 1;
		}
		if (!entries.empty())
		{
			colliding = (entries.find(newCall.uid) != entries.end());
		}
	} while (colliding);

	entries[newCall.uid] = newCall;

	return &entries[newCall.uid];
}

Call* Calls::FindByUid(unsigned int uid)
{
	ScopedLock<Mutex> lock(mutex);
	std::map<unsigned int, Call>::iterator iter;
	iter = entries.find(uid);
	if (iter == entries.end())
		return NULL;
	else
		return &iter->second;
}

Call* Calls::FindByAutoAnswerTimer(const Extctrls::TTimer *tmr)
{
	ScopedLock<Mutex> lock(mutex);
	std::map<unsigned int, Call>::iterator iter;
	for (iter = entries.begin(); iter != entries.end(); ++iter)
	{
		Call &call = iter->second;
		if (call.tmrAutoAnswer == tmr)
		{
			return &call;
		}
	}
	return NULL;
}

Call* Calls::GetCurrentCall(void)
{
	ScopedLock<Mutex> lock(mutex);
	if (currentCallUid != Call::INVALID_UID)
	{
		Call *call = FindByUid(currentCallUid);
		return call;
	}
	return NULL;
}

unsigned int Calls::GetCurrentCallUid(void)
{
	ScopedLock<Mutex> lock(mutex);
	return currentCallUid;
}

int Calls::SetCurrentCallUid(unsigned int uid)
{
	ScopedLock<Mutex> lock(mutex);
	if (currentCallUid == uid)
		return 0;
	const Call* call = FindByUid(uid);
	if (call == NULL)
		return -1;
	if (call->btnId >= 0)
	{
		TProgrammableButton *btn = buttons.GetBtn(call->btnId);
		OnLineButtonClick(call->btnId, btn);
	}
	return 0;
}

Call& Calls::GetPreviousCall(void)
{
	ScopedLock<Mutex> lock(mutex);
	return previousCall;
}

void Calls::SetPreviousCall(const Call &call)
{
	ScopedLock<Mutex> lock(mutex);
	previousCall = call;
	// timer is owned by the original call (deleted with it)
	previousCall.tmrAutoAnswer = NULL;
}

void Calls::Clear(void)
{
	ScopedLock<Mutex> lock(mutex);
	entries.clear();
}

void Calls::RemoveByUid(unsigned int uid)
{
	ScopedLock<Mutex> lock(mutex);
	entries.erase(uid);
	// button "down" state is not changed
}

std::vector<unsigned int> Calls::GetUids(void)
{
	ScopedLock<Mutex> lock(mutex);
	std::vector<unsigned int> ret;
	std::map<unsigned int, Call>::iterator iter;
	for (iter = entries.begin(); iter != entries.end(); ++iter)
	{
		ret.push_back(iter->first);
	}
	return ret;
}

std::vector<Calls::CallInfo> Calls::GetCallsInfo(void)
{
	ScopedLock<Mutex> lock(mutex);
	std::vector<CallInfo> ret;
	ret.reserve(entries.size());
	for (std::map<unsigned int, Call>::const_iterator iter = entries.begin(); iter != entries.end(); ++iter)
	{
		const Call &call = iter->second;
		CallInfo info;
		info.uid = call.uid;
		info.incoming = call.incoming;
		info.btnId = call.btnId;
		info.state = call.GetState();
		info.isStream = call.isStream;
		ret.push_back(info);
	}
	return ret;
}

unsigned int Calls::Count(void)
{
	ScopedLock<Mutex> lock(mutex);
	return entries.size();
}

unsigned int Calls::CountStreams(void)
{
	ScopedLock<Mutex> lock(mutex);
	unsigned int count = 0;
	std::map<unsigned int, Call>::iterator iter;
	for (iter = entries.begin(); iter != entries.end(); ++iter)
	{
		if (iter->second.isStream)
			count++;
	}
	return count;
}

unsigned int Calls::CountCalls(void)
{
	ScopedLock<Mutex> lock(mutex);
	return entries.size() - CountStreams();
}

void Calls::ResumeHeldCallIfNoActive(void)
{
	// only undoes the hold made by switching calls; without auto hold the user decides
	if (!appSettings.Calls.autoHoldWhenSwitchingCalls)
		return;

	unsigned int heldUid = Call::INVALID_UID;
	{
		ScopedLock<Mutex> lock(mutex);
		unsigned int heldCount = 0;
		std::map<unsigned int, Call>::iterator iter;
		for (iter = entries.begin(); iter != entries.end(); ++iter)
		{
			const Call &call = iter->second;
			if (call.isStream)
				continue;	// stream does not make call "active" here
			if (call.GetState() == Callback::CALL_STATE_INCOMING)
				return;		// ringing: leave held call as it is
			if (call.hold)
			{
				if (!call.holdAuto)
					return;		// call held on purpose: leave it, the user is managing the calls
				heldUid = call.uid;
				heldCount++;
			}
			else if (call.GetState() != Callback::CALL_STATE_CLOSED)
			{
				return;		// active call exists
			}
		}
		if (heldCount != 1)
			return;
	}

	// outside of lock: setHold() sends a command to the UA thread
	Call *held = FindByUid(heldUid);
	if (held)
	{
		LOG("Call %u: resumed, other call ended\n", heldUid);
		held->setHold(false);
		buttons.UpdateBtnState(Button::HOLD, false);
	}
}

unsigned int Calls::CountIncoming(void)
{
	ScopedLock<Mutex> lock(mutex);
	unsigned int count = 0;
	std::map<unsigned int, Call>::iterator iter;
	for (iter = entries.begin(); iter != entries.end(); ++iter)
	{
		if(iter->second.GetState() == Callback::CALL_STATE_INCOMING)
			count++;
	}
	return count;
}

bool Calls::HasLineButtons(void)
{
	ScopedLock<Mutex> lock(mutex);
	return !lineButtonIds.empty();
}

int Calls::AssignLineButton(Call *call, bool outgoing, int &btnId)
{
	// entries are also changed by the user agent thread (incoming calls: Alloc); the mutex is recursive
	ScopedLock<Mutex> lock(mutex);
	if (lineButtonIds.empty())
	{
		// single-call configuration
		btnId = -1;
		if (entries.size() == 1)
		{
            currentCallUid = call->uid;
			return 0;	// no button assigned - none needed
		}
		else
		{
			// deny second call in single-call configuration
			return -1;
		}
	}
	else
	{
		if (outgoing)
		{
			// try button in "down" state first
			for (std::set<unsigned int>::iterator iter = lineButtonIds.begin(); iter != lineButtonIds.end(); ++iter)
			{
				unsigned int id = *iter;
				const TProgrammableButton *btn = buttons.GetBtn(*iter);
				if (!btn || !btn->GetDown())
					continue;
				const Call *callFromBtn = FindCallFromLineButton(id);
				if (callFromBtn == NULL)
				{
					call->btnId = id;
					btnId = call->btnId;
					currentCallUid = call->uid;
					call->ShowOnLineButton();
					return 0;
				}
			}
		}

		for (std::set<unsigned int>::iterator iter = lineButtonIds.begin(); iter != lineButtonIds.end(); ++iter)
		{
			unsigned int id = *iter;
			const Call *callFromBtn = FindCallFromLineButton(id);
			if (callFromBtn == NULL)
			{
				call->btnId = id;
				btnId = call->btnId;
				// a new SIP call also becomes current if the current entry is an RTP stream:
				// answer / talk / OK keys act on the call, not on the stream
				const Call *current = GetCurrentCall();
				bool replacesStream = (call->isStream == false && current != NULL && current != call && current->isStream);
				if (Count() == 1 || replacesStream)
				{
					TProgrammableButton *btn = buttons.GetBtn(*iter);
					if (btn)
					{
						for (std::set<unsigned int>::iterator iter2 = lineButtonIds.begin(); iter2 != lineButtonIds.end(); ++iter2)
						{
							TProgrammableButton *btn2 = buttons.GetBtn(*iter2);
							if (btn2 && btn2->GetDown())
							{
								btn2->SetDown(false);
							}
						}
						btn->SetDown(true);
					}
					currentCallUid = call->uid;
				}
				else
				{
					const TProgrammableButton *btn = buttons.GetBtn(*iter);
					if (btn && btn->GetDown())
					{
						currentCallUid = call->uid;
					}
				}
				call->ShowOnLineButton();
				return 0;
			}
		}
		// failed to assign LINE button for the call
		return -1;
	}
}

void Calls::OnLineButtonClick(int id, TProgrammableButton* btn)
{
	ScopedLock<Mutex> lock(mutex);
	assert(lineButtonIds.find(id) != lineButtonIds.end());	// sanity check

	bool autoHold = appSettings.Calls.autoHoldWhenSwitchingCalls;

	for (std::set<unsigned int>::iterator iter = lineButtonIds.begin(); iter != lineButtonIds.end(); ++iter)
	{
		if (*iter == id)
			continue;
		TProgrammableButton *btn = buttons.GetBtn(*iter);
		if (btn && btn->GetDown())
		{
			btn->SetDown(false);
			if (autoHold)
			{
				Call *call = FindCallFromLineButton(*iter);
				if (call)
				{
					call->setHold(true, true);
				}
			}
		}
	}

	if (btn)
		btn->SetDown(true);
	Call *call = FindCallFromLineButton(id);
	if (call)
	{
		currentCallUid = call->uid;
		if (autoHold)
			call->setHold(false);
		buttons.UpdateBtnState(Button::HOLD, call->hold);
	}
	else
	{
		currentCallUid = Call::INVALID_UID;
		buttons.UpdateBtnState(Button::HOLD, false);
		buttons.UpdateBtnState(Button::MUTE, false);
	}
}

void Calls::OnButtonConfigChange(void)
{
	ScopedLock<Mutex> lock(mutex);

    std::set<unsigned int> prevLineButtonIds = lineButtonIds;

	lineButtonIds.clear();
	for (unsigned int i=0; i<buttons.btnConf.size(); i++)
	{
		if (buttons.btnConf[i].type == Button::LINE)
		{
			lineButtonIds.insert(i);
		}
	}

	std::map<unsigned int, Call>::iterator iter;

	// disconnect current call if switching from single-call to multi-call configuration
	if (prevLineButtonIds.size() < 1 && lineButtonIds.size() >= 1)
	{
		for (iter = entries.begin(); iter != entries.end(); ++iter)
		{
			Call &call = iter->second;
			call.disconnecting = true;
			UA->Hangup(call.uid);
		}
	}
	else
	{
		// check if any line button in use was removed, disconnect associated calls
		for (iter = entries.begin(); iter != entries.end(); ++iter)
		{
			Call &call = iter->second;
			if (call.btnId >= 0 && lineButtonIds.find(call.btnId) == lineButtonIds.end())
			{
				LOG("Disconnecting call %u because associated LINE button %u was removed\n", call.uid, call.btnId);
				call.disconnecting = true;
				UA->Hangup(call.uid);
			}
		}
	}
}

void Calls::SetHold(bool state)
{
	ScopedLock<Mutex> lock(mutex);
	for(std::map<unsigned int, Call>::iterator iter = entries.begin(); iter != entries.end(); ++iter)
	{
		iter->second.setHold(state);
	}
}
