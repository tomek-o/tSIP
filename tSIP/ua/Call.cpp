#pragma hdrstop

#include "Call.h"
#include "Calls.h"
#include "ControlQueue.h"
#include "Settings.h"
#include "buttons/ProgrammableButtons.h"
#include "buttons/ProgrammableButton.h"
#include "PhoneInterface.h"
#include "Globals.h"
#include "Log.h"
#include "common/TelecomUtils.h"
#include <SysUtils.hpp>

#include <ExtCtrls.hpp>

#pragma package(smart_init)

Call::~Call(void)
{
	if (tmrAutoAnswer)
		delete tmrAutoAnswer;
}

void Call::reset(void)
{
	if (tmrAutoAnswer)
	{
		delete tmrAutoAnswer;
		tmrAutoAnswer = NULL;
	}
	Call defaultCall;
    *this = defaultCall;
}

void Call::setHold(bool state, bool automatic)
{
	if (isStream)
		return;
	if (connected == false && progress == false)
	{
		if (state)
		{
			LOG("Call %u: no media yet, cannot hold\n", uid);
			state = false;
		}
		if (hold == state)
		{
			return;
		}
	}
	if (hold == state)
	{
		LOG("Call %u: no need to change hold state to %d\n", uid, static_cast<int>(state));
		return;
	}
	LOG("Call %u: changing hold state to %d\n", uid, static_cast<int>(state));
	hold = state;
	holdAuto = state && automatic;
	UA->Hold(uid, state);
	if (uid == Calls::GetCurrentCallUid())
	{
		buttons.UpdateBtnState(Button::HOLD, state);
	}
	ShowOnLineButton();
}

bool Call::setSidetone(bool state, unsigned int level)
{
	if (connected == false && progress == false)
	{
		if (state)
			LOG("Call %u: no audio yet, cannot enable sidetone\n", uid);
		state = false;
	}
	if (level > 200)
		level = 200;
	LOG("Call %u: sidetone %s, level %u%%\n", uid, state ? "on" : "off", level);
	sidetone = state;
	sidetoneLevel = level;
	UA->Sidetone(uid, state, level);
	return sidetone;
}

void Call::setMute(bool state)
{
	if (connected == false && progress == false)
		state = false;
	if (mute == state)
	{
		LOG("Call %u: no need to change mute state to %d\n", uid, static_cast<int>(state));
		return;
	}
	LOG("Call %u: changing mute state to %d\n", uid, static_cast<int>(state));
	mute = state;
	UA->Mute(uid, state);
	if (uid == Calls::GetCurrentCallUid())
	{
		buttons.UpdateBtnState(Button::MUTE, state);
	}
	PhoneInterface::UpdateMuteState(uid, static_cast<int>(state));
	ShowOnLineButton();
}

AnsiString Call::getPeerUri(void) const
{
	if (appSettings.Display.bUsePAssertedIdentity)
	{
		if (paiPeerUri != "")
			return paiPeerUri;
	}
	return uri;
}

AnsiString Call::getPeerName(void) const
{
	if (appSettings.Display.bUsePAssertedIdentity)
	{
		if (paiPeerUri != "")	// using uri to check if header line is present as it shouldn't be empty
			return paiPeerName;
	}
	return peerName;
}

AnsiString Call::getPeerNameOrResolved(void) const
{
	AnsiString sipName = getPeerName();
	if (resolvedName != "" && (resolvedNamePriority > 0 || sipName == ""))
		return resolvedName;
	return sipName;
}

AnsiString Call::getStateName(void) const
{
	return Callback::GetCallStateName(state);
}

AnsiString Call::getStateTranslatedName(void) const
{
	return Callback::GetCallStateTranslatedName(state);
}

AnsiString Call::getStateDescription(void) const
{
	if (sipReason != "")
		return sipReason;
	return Callback::GetCallStateDescription(state);
}

AnsiString Call::getStateTranslatedDescription(void) const
{
	if (sipReason != "")
		return sipReason;
	return Callback::GetCallStateTranslatedDescription(state);
}

void Call::ShowOnLineButton(void) const
{
	if (btnId < 0)
		return;

	TProgrammableButton *btn = buttons.GetBtn(btnId);
	if (btn == NULL)
		return;

	if (isStream)
	{
		AnsiString caption = "Stream: " + uri;
		btn->SetCaption(caption);
		AnsiString caption2 = (streamFile != "") ? ExtractFileName(streamFile) : AnsiString("audio input");
		caption2 += (state == Callback::CALL_STATE_ESTABLISHED) ? ", streaming" : ", starting";
		if (mute)
			caption2 += ", MUTE";
		btn->SetCaption2(caption2);
		return;
	}

	AnsiString caption;
	AnsiString clip = GetClip(getPeerUri(), appSettings.Display.bUserOnlyClip);
	AnsiString peer = getPeerNameOrResolved();
	if (peer == "")
	{
		caption.sprintf("%s", clip.c_str());
	}
	else
	{
		caption.sprintf("%s, %s", clip.c_str(), peer.c_str());
	}
	btn->SetCaption(caption);

	AnsiString caption2;
	caption2.sprintf("%s", getStateTranslatedName().c_str());
	if (hold)
		caption2 += ", HOLD";
	if (mute)
		caption2 += ", MUTE";
	btn->SetCaption2(caption2);
}

void Call::SetState(Callback::ua_state_e state)
{
	this->state = state;
	ShowOnLineButton();
}

void Call::SetInitialState(Callback::ua_state_e state)
{
	this->state = state;
}

