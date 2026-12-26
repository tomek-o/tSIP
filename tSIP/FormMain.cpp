//---------------------------------------------------------------------------

#include <vcl.h>
#pragma hdrstop

#include <map>

#include "FormMain.h"
#include "CommandLine.h"
#include "Paths.h"
#include "RecordingFile.h"
#include "VideoRawDump.h"
#include "baresip_base_config.h"
#include "PluginV2Methods.h"
#include "Bitmaps.h"
#include "Branding.h"
#include "AppStatus.h"
#include "FormAbout.h"
#include "FormSettings.h"
#include "FormSettingsPatch.h"
#include "FormAccount.h"
#include "FormHistory.h"
#include "FormButtonContainer.h"
#include "ButtonContainers.h"
#include "FormButtonEdit.h"
#include "History.h"
#include "FormContacts.h"
#include "Contacts.h"
#include "FormContactPopup.h"
#include "FormContactEditor.h"
#include "FormTrayNotifier.h"
#include "FormLog.h"
#include "Log.h"
#include "UaMain.h"
#include "UaGlobals.h"
#include "FormPublish.h"
#include "Calls.h"
#include "UaCustomRequests.h"
#include "ControlQueue.h"
#include "Callback.h"
#include "CallbackQueue.h"
#include "CustomDateUtils.hpp"
#include "ProgrammableButton.h"
#include "ProgrammableButtons.h"
#include "ScriptExec.h"
#include "HotKeys.h"
#include "FormMessage.h"
#include "PhoneInterface.h"
#include "FormContactsCsvImport.h"
#include "FormLuaScript.h"
#include "FormScriptPluginVariables.h"
#include "Troubleshooting.h"
#include "FormTroubleshooting.h"
#include "SIMPLE_Messages.h"
#include "MessageHistory.h"
#include "Globals.h"
#include "PortaudioLock.h"
#include "Translate.h"
#include "common\Utilities.h"
#include "common\ScopedLock.h"
#include "common\TelecomUtils.h"
#include "common\Unicode.h"
#include "common\OS.h"
#include "common\TrayIcon.h"
#include "common\base64.h"

#include "common/Autostart.h"
#include <Clipbrd.hpp>
#include <algorithm>
#include <assert.h>
#include <stdio.h>
#include <math.h>

//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"

#define ARRAY_SIZE(a)    (sizeof(a)/sizeof(a[0]))

TfrmMain *frmMain;

namespace {
	AnsiString asTransferHint = "Transfer to... [Enter]";
	bool useOwnTrayIcon = false;

	/** Summary state of streams (paging TX, call subtype - see Call::isStream): any stream active;
		for v1 plugins (SetPagingTxState), Lua GetStreamingState and "on streaming state" script */
	struct PagingTx {
		bool active;
		int state;				///< as in Callback
		PagingTx(void):
			active(false),
			state(0)
		{}
	} pagingTx;
	struct Registration {
		bool known;			///< any registration state received for account
		int state;
		AnsiString prm;		///< failure reason
		Registration(void):
			known(false),
			state(0)
		{}
	};
	/** Registration state for each account (key = account id) */
	std::map<int, Registration> registrations;

	Contacts::Entry *lastContactEntry = NULL;
	void ShowContactPopup(Contacts::Entry *entry)
	{
        assert(entry);
		if (frmContactPopup->isNoteModified() && !appSettings.Contacts.storeNoteInSeparateFile)
		{
            frmContactPopup->UpdateEntry();
			/** \todo Limit write frequency
			*/
			contacts.Write();
		}
		frmContactPopup->SetData(entry, appSettings.Contacts.storeNoteInSeparateFile);
		frmContactPopup->Visible = true;	// steals focus
		//ShowWindow(frmContactPopup->Handle,SW_SHOWNOACTIVATE);
		//SetWindowPos(frmContactPopup->Handle, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
		if (appSettings.Scripts.onContactNoteOpen != "")
		{
			AnsiString asScriptFile;
			bool handled = true;
			asScriptFile.sprintf("%s\\scripts\\%s", Paths::GetProfileDir().c_str(), appSettings.Scripts.onContactNoteOpen.c_str());
			frmMain->RunScriptFile(SCRIPT_SRC_ON_CONTACT_NOTE_OPEN, -1, asScriptFile.c_str(), handled);
		}
	}

	void OpenContactFile(Contacts::Entry *entry)
	{
		if (entry->file != "")
		{
			ShellExecute(NULL, "open", entry->file.c_str(), NULL, NULL, SW_SHOWNORMAL); 
		}
	}

	AnsiString GetPeerName(AnsiString displayName)
	{
		if (appSettings.Display.bDecodeUtfDisplayToAnsi)
			return ::Utf8ToAnsi(displayName);
		else
			return displayName;
	}

	PhoneInterface::CallInfoV2 GetCallInfoV2(unsigned int uid, Callback::ua_state_e state)
	{
		PhoneInterface::CallInfoV2 info;
		info.uid = uid;
		info.state = state;
		Call *call = Calls::FindByUid(uid);
		if (call)
		{
			info.hasDetails = true;
			info.incoming = call->incoming;
			info.peerUri = ::AnsiToUtf8(call->getPeerUri());
			info.peerName = PluginV2Methods::PeerNameToUtf8(call->getPeerName());
			info.resolvedName = ::AnsiToUtf8(call->resolvedName);
			info.accountId = call->accountId;
			info.isStream = call->isStream;
		}
		return info;
	}

	AnsiString GetContactsFileName(void)
	{
		AnsiString asContactsFile;
		if (appSettings.Contacts.file != "")
		{
			asContactsFile = appSettings.Contacts.file;
		}
		else
		{
			asContactsFile.sprintf("%s\\%s_contacts.json", Paths::GetProfileDir().c_str(),
				ChangeFileExt(ExtractFileName(Application->ExeName), "").c_str());
		}
		return asContactsFile;
	}

	void UpdateContactsFile(void)
	{
		AnsiString asContactsFile = GetContactsFileName();

		contacts.SetFilename(asContactsFile);
		contacts.Read();
		if (frmContactPopup)
		{
			frmContactPopup->Close();
		}
		if (frmContactEditor)
		{
        	frmContactEditor->Close();
		}
	}

	void SetStatus(AnsiString text)
	{
		SetAppStatus("FormMain", 0, text);
	}

	// the selfview window is put on a programmable button only when picture-in-picture is off
	void* GetSelfviewParentHandle(void)
	{
		if (appSettings.video.enabled && appSettings.uaConf.video.selfview.enabled &&
			!appSettings.uaConf.video.selfview.pip &&
			appSettings.uaConf.video.selfview.displayParentType == 1)
		{
			TProgrammableButton *btn = buttons.GetBtn(appSettings.uaConf.video.selfview.displayParentId);
			if (btn)
				return btn->Handle;
		}
		return NULL;
	}

	void* GetDisplayParentHandle(void)
	{
		if (appSettings.video.enabled)
		{
			switch (appSettings.video.displayParentType)
			{
			case VideoConf::DISPLAY_PARENT_NONE:
				break;
			case VideoConf::DISPLAY_PARENT_BUTTON:
			{
				TProgrammableButton *btn = buttons.GetBtn(appSettings.video.displayParentId);
				if (btn)
					return btn->Handle;
				break;
			}
			default:
				break;
			}
		}
		return NULL;
	}
}

void TfrmMain::TranslateForm(void* obj)
{
	TfrmMain *frm = reinterpret_cast<TfrmMain*>(obj);
	assert(frm);
	TRANSLATE_TMP("TfrmMain.btnMakeCall", frm->btnMakeCall->Caption);
	TRANSLATE_TMP("TfrmMain.btnHangup", frm->btnHangup->Caption);
	TRANSLATE_TMP("TfrmMain.tsDialpad", frm->tsDialpad->Caption);
	TRANSLATE_TMP("TfrmMain.tsContacts", frm->tsContacts->Caption);
	TRANSLATE_TMP("TfrmMain.tsHistory", frm->tsHistory->Caption);
	TRANSLATE_TMP("TfrmMain.miFile", frm->miFile->Caption);
	TRANSLATE_TMP("TfrmMain.miView", frm->miView->Caption);
	TRANSLATE_TMP("TfrmMain.miSettings", frm->miSettings->Caption);
	TRANSLATE_TMP("TfrmMain.miTools", frm->miTools->Caption);
	TRANSLATE_TMP("TfrmMain.miHelp", frm->miHelp->Caption);
	TRANSLATE_TMP("TfrmMain.miMinimizeTray", frm->miMinimizeTray->Caption);
	TRANSLATE_TMP("TfrmMain.miExit", frm->miExit->Caption);
	TRANSLATE_TMP("TfrmMain.miViewLog", frm->miViewLog->Caption);
	TRANSLATE_TMP("TfrmMain.miCommonSettings", frm->miCommonSettings->Caption);
	TRANSLATE_TMP("TfrmMain.miSettingsPatch", frm->miSettingsPatch->Caption);
	TRANSLATE_TMP("TfrmMain.miPatchButtonSettings", frm->miPatchButtonSettings->Caption);
	TRANSLATE_TMP("TfrmMain.miImportContactsFromCsv", frm->miImportContactsFromCsv->Caption);
	TRANSLATE_TMP("TfrmMain.miImportContactsFromXml", frm->miImportContactsFromXml->Caption);
	TRANSLATE_TMP("TfrmMain.miExportContactsToCsv", frm->miExportContactsToCsv->Caption);
	TRANSLATE_TMP("TfrmMain.miClearCallsHistory", frm->miClearCallsHistory->Caption);
	TRANSLATE_TMP("TfrmMain.miRefreshTranslationFromFile", frm->miRefreshTranslationFromFile->Caption);
	TRANSLATE_TMP("TfrmMain.miScripting", frm->miScripting->Caption);
	TRANSLATE_TMP("TfrmMain.miScriptPluginVariables", frm->miScriptPluginVariables->Caption);	
	TRANSLATE_TMP("TfrmMain.miMessages", frm->miMessages->Caption);
	TRANSLATE_TMP("TfrmMain.miTroubleshooting", frm->miTroubleshooting->Caption);
	TRANSLATE_TMP("TfrmMain.miAbout", frm->miAbout->Caption);
	Translate("TfrmMain.edTransferHint", asTransferHint);
}

//---------------------------------------------------------------------------
static bool uaDisabled = false;	///< SIP user agent was not started (disabled in settings)

__fastcall TfrmMain::TfrmMain(TComponent* Owner)
	: TForm(Owner),
	initialScaling(1.0),
	trIcon(NULL),
	muteRing(false),
	notificationIconState(false),
	errorIconState(false),
	appState(Callback::APP_STATE_UNKNOWN),
	appStartFailCount(0),
	tmrKeepForeground(NULL),
	keepForegroundSuspendedByUi(false),
	keepForegroundSuspendedByPlugin(false)
{
	srand(time(0));
	tmrKeepForeground = new TTimer(this);
	tmrKeepForeground->Enabled = false;
	tmrKeepForeground->Interval = 500;
	tmrKeepForeground->OnTimer = tmrKeepForegroundTimer;
	RegisterTranslationCb(this, TranslateForm);
	lbl2ndParty->Caption = "";
	lbl2ndPartyDesc->Caption = "";
	lblCallState->Caption = "";
	frmHistory = new TfrmHistory(this->tsHistory, &history, appSettings.history, &MakeCallOnAccount, &OnPhonebookEdit, &OnHttpQuery);
	frmHistory->Scale(appSettings.gui.scalingPct);
	frmHistory->Parent = tsHistory;
	frmHistory->Visible = true;

	frmContacts = new TfrmContacts(this->tsContacts, &contacts, &MakeCall);
	frmContacts->Scale(appSettings.gui.scalingPct);
	frmContacts->Parent = tsContacts;
	frmContacts->Visible = true;
	frmContacts->FilterUsingNote(appSettings.Contacts.filterUsingNote);
	frmContacts->StoreNoteInSeparateFile(appSettings.Contacts.storeNoteInSeparateFile);

	if (appSettings.frmMain.bNoTrayIcon == false)
	{
		trIcon = new TrayIcon(this);
		trIcon->OnLeftBtnDown = OnTrayIconLeftBtnDown;
		trIcon->SetPopupMenu(popupTray);
		trIcon->SetIcon(Application->Icon);
		trIcon->ShowInTray(true);
	}

	TfrmLuaScript::SetCallbackRunScript(&RunScript);
	PhoneInterface::SetCallbackRunScript(&RunScript);
	SIMPLE_Messages::SetCallbackRunScriptFile(&RunScriptFile2);

	if (appSettings.frmMain.trayNotificationImage != "")
	{
		Graphics::TBitmap *bmp = new Graphics::TBitmap();
		try
		{
			bmp->LoadFromFile(Paths::GetFullImgName(appSettings.frmMain.trayNotificationImage));
			imgListIcons->Clear();
			imgListIcons->Add(bmp, NULL);
		}
		catch (...)
		{
			ShowMessage("Failed to load image for tray notification - check configuration");
		}
		delete bmp;
	}

	pnlMain->DoubleBuffered = true;	// removes call timer label flickering on update
	pnlCallControls->DoubleBuffered = true;
	pnlDialpad->DoubleBuffered = true;

	Application->OnRestore = OnRestore;
}

__fastcall TfrmMain::~TfrmMain()
{
	UnregisterTranslationCb(this);
	if (trIcon)
	{
		delete trIcon;
		trIcon = NULL;
	}
	PortaudioLockShutdown();
	FreeBitmapResources();
}

//---------------------------------------------------------------------------
void __fastcall TfrmMain::FormCreate(TObject *Sender)
{
	// volume sliders with VU meter; created in code, owned by this form
	trbarSoftvolMic = new VolumeSlider(this);
	trbarSoftvolMic->Parent = pnlDialpad;
	trbarSoftvolSpeaker = new VolumeSlider(this);
	trbarSoftvolSpeaker->Parent = pnlDialpad;

	LoadTranslation();
	UpdateAutostart();

	if (appSettings.frmMain.bUseCustomCaption)
	{
		this->Caption = appSettings.frmMain.customCaption;
	}
	else
	{
		this->Caption = Branding::appName;
	}
	tsDialpad->Visible = !appSettings.frmMain.bHideDialpad;
	tsDialpad->TabVisible = !appSettings.frmMain.bHideDialpad;
	pnlCallControls->Visible = !appSettings.frmMain.bHideCallPanel;
	btnMakeCall->Visible = !appSettings.frmMain.bHideMakeCallButton;
	btnHangup->Visible = !appSettings.frmMain.bHideHangupButton;
	pnlMain->Visible = !appSettings.frmMain.bHideMainPanel;

#if 0 // this MIGHT work for scaling scrollbar width - not working
	TNonClientMetrics NCMet;
	memset(&NCMet, 0, sizeof(NCMet));
	// get the current metrics
	SystemParametersInfo(SPI_GETNONCLIENTMETRICS, sizeof(NCMet), &NCMet, 0);
	// set the new metrics
	NCMet.iScrollWidth = 30;
	SystemParametersInfo(SPI_SETNONCLIENTMETRICS, sizeof(NCMet), &NCMet, SPIF_SENDCHANGE);
#endif
	this->ScaleBy(appSettings.gui.scalingPct, 100);

	if (appSettings.frmMain.bHideMouseCursor)
	{
		Screen->Cursor = crNone;
	}

	UpdateContactsFile();

	contacts.addObserver(*this);

	/** \note must be initialized AFTER contacts */
	AnsiString asHistoryFile;
	asHistoryFile.sprintf("%s\\%s_history.json", Paths::GetProfileDir().c_str(),
		ChangeFileExt(ExtractFileName(Application->ExeName), "").c_str());
	history.SetFilename(asHistoryFile);
	history.Read(&OnGetContactName);

	AnsiString asMessageHistoryDir;
	asMessageHistoryDir.sprintf("%s\\messages", Paths::GetProfileDir().c_str());
	MessageHistory::SetDir(asMessageHistoryDir);

	initialScaling = static_cast<double>(appSettings.gui.scalingPct) / 100;
	UpdateSize();
	SetMainWindowLayout(appSettings.frmMain.layout);
	btnSpeedDialPanel->Visible = !appSettings.frmMain.bHideSpeedDialToggleButton;
	UpdateDialpad();

	this->Top = appSettings.frmMain.iPosY;
	this->Left = appSettings.frmMain.iPosX;
	if (appSettings.frmMain.bAlwaysOnTop)
		this->FormStyle = fsStayOnTop;
	else
		this->FormStyle = fsNormal;
	if (appSettings.frmMain.bWindowMaximized)
		this->WindowState = wsMaximized;
	UpdateLogConfig();

	SetSpeedDial(appSettings.frmMain.bSpeedDialVisible);
	UpdateBitmaps();
	miSettings->Visible = !appSettings.frmMain.bHideSettings;
	miView->Visible = !appSettings.frmMain.bHideView;
	miTools->Visible = !appSettings.frmMain.bHideTools;
	miHelp->Visible = !appSettings.frmMain.bHideHelp;
	miMessages->Visible = appSettings.uaConf.messages.enabled;
	miSeparatorMessages->Visible = appSettings.uaConf.messages.enabled;

	trbarSoftvolMic->Position = trbarSoftvolMic->Max + trbarSoftvolMic->Min - appSettings.uaConf.audioSoftVol.tx;
	trbarSoftvolSpeaker->Position = trbarSoftvolSpeaker->Max + trbarSoftvolSpeaker->Min - appSettings.uaConf.audioSoftVol.rx;
	// handlers after initial positions: they store settings and update the UA volume
	trbarSoftvolMic->OnChange = trbarSoftvolMicChange;
	trbarSoftvolSpeaker->OnChange = trbarSoftvolSpeakerChange;

	if (appSettings.frmMain.bKioskMode)
	{
		SetKioskMode(appSettings.frmMain.bKioskMode);
	}
	else
	{
		if (appSettings.frmMain.bHideStatusBar)
		{
			StatusBar->Visible = false;
		}
		if (appSettings.frmMain.bHideMainMenu)
		{
			this->Menu = NULL;
		}
		if (appSettings.frmMain.bBorderless)
		{
        	this->BorderStyle = bsNone;
		}
	}

	cbCallURI->Clear();
	UpdateCallHistory();

	{
		// Lua: run once empty script to fill global function list used by Lua help and Scintilla highlighting
		bool breakRequest = false;
		bool handled = true;
		RunScript(SCRIPT_SRC_SCRIPT_WINDOW, -1, "", breakRequest, handled);
	}
}
//---------------------------------------------------------------------------

void TfrmMain::InitButtons(void)
{
	AnsiString asButtonsFile;
	asButtonsFile.sprintf("%s\\%s_buttons.json", Paths::GetProfileDir().c_str(),
		ChangeFileExt(ExtractFileName(Application->ExeName), "").c_str());
	buttons.SetFilename(asButtonsFile);
	int btnReadStatus = buttons.Read();
	if (btnReadStatus != 0)
	{
		LOG("Failed to read button configuration (status = %d), existing file was left unchanged\n", btnReadStatus);
	}
	buttons.UpdateContacts(appSettings.uaConf.contacts);

	buttons.SetScalingPercentage(appSettings.gui.scalingPct);
	const float scale = static_cast<float>(appSettings.gui.scalingPct) / 100;

	{
		const int id = BUTTON_CONTAINER_DIALPAD;
		TfrmButtonContainer *frmButtonContainerBasic = new TfrmButtonContainer(
			this->pnlDialpad,
			buttons,
			id, true,
			this->pnlDialpad->Width, this->pnlDialpad->Height, appSettings.gui.scalingPct,
			&OnSetKeepForeground,
			false, appSettings.frmSpeedDial.statusPanelHeight, appSettings.frmSpeedDial.hideEmptyStatus);
		frmButtonContainerBasic->Parent = this->pnlDialpad;
		frmButtonContainerBasic->ApplyConfig();
		frmButtonContainerBasic->Visible = true;
		frmButtonContainers[id] = frmButtonContainerBasic;
	}
	
	{
		const int id = BUTTON_CONTAINER_MAIN;
		TfrmButtonContainer *& container = frmButtonContainers[id];
		container = new TfrmButtonContainer(this,
			buttons,
			id, false,
			300, 0, appSettings.gui.scalingPct,
			&OnSetKeepForeground,
			appSettings.frmSpeedDial.showStatus, appSettings.frmSpeedDial.statusPanelHeight, appSettings.frmSpeedDial.hideEmptyStatus);
		container->Parent = this;
		container->ApplyConfig();
		container->Align = alClient;
		container->Visible = true;
		container->SendToBack();
	}

	{
		const int id = BUTTON_CONTAINER_CALL_PANEL;
		TfrmButtonContainer *& container = frmButtonContainers[id];
		container = new TfrmButtonContainer(this->pnlCallControls,
			buttons,
			id, true,
			this->pnlCallControls->Width, this->pnlCallControls->Height, appSettings.gui.scalingPct,
			&OnSetKeepForeground,
			false, appSettings.frmSpeedDial.statusPanelHeight, appSettings.frmSpeedDial.hideEmptyStatus);
		container->Parent = this->pnlCallControls;
		container->ApplyConfig();
		//container->Align = alClient;
		container->Visible = true;

		lbl2ndPartyDesc->Font->Size *= scale;
		lbl2ndParty->Font->Size *= scale;
		lblCallState->Font->Size *= scale;
		btnSpeedDialPanel->Font->Size *= scale;
	}

	{
		const int id = BUTTON_CONTAINER_TRAY_NOTIFIER;
		TfrmButtonContainer *& container = frmButtonContainers[id];
		container = new TfrmButtonContainer(frmTrayNotifier,
			buttons,
			id, true,
			300, 0, appSettings.trayNotifier.scalingPct,	// buttons here follow the tray notifier's own scaling, not the main GUI scaling
			&OnSetKeepForeground,
			false, appSettings.frmSpeedDial.statusPanelHeight, appSettings.frmSpeedDial.hideEmptyStatus);
		container->Parent = frmTrayNotifier;
		container->ApplyConfig();
		container->SendToBack();
		container->Align = alClient;
		container->Visible = true;
	}

	buttons.Create(this, appSettings.gui.scalingPct,
		&OnProgrammableBtnClick,
		&OnProgrammableBtnMouseUpDown,
		&OnSetKeepForeground,
		&OnRestartUa
		);
	buttons.UseContextMenu(appSettings.frmMain.bSpeedDialPopupMenu);

	UpdateAutoAnswer();
	UpdateAccountButtons();
	Calls::OnButtonConfigChange();
}

/** set when the application is closing (Finalize); the user agent is stopped after that, which processes messages */
static bool appFinalized = false;

namespace {

/** History entry of a call that ends now */
History::Entry MakeHistoryEntry(const Call &call)
{
	History::Entry entry;
	DecodeDateTime(call.timestamp,
		entry.timestamp.year, entry.timestamp.month, entry.timestamp.day,
		entry.timestamp.hour, entry.timestamp.min, entry.timestamp.sec,
		entry.timestamp.msec);
	entry.uri = call.uri.c_str();
	entry.peerName = call.peerName.c_str();
	entry.paiUri = call.paiPeerUri.c_str();
	entry.paiPeerName = call.paiPeerName.c_str();
	entry.resolvedName = call.resolvedName;
	entry.resolvedNamePriority = call.resolvedNamePriority;
	entry.incoming = call.incoming;
	entry.stream = call.isStream;
	entry.codecName = call.codecName;
	entry.rtp = call.rtpSummary;
	if (call.connected)
	{
		entry.time = SecondsBetween(Now(), call.timeTalkStart) + 1;
	}
	else
	{
		entry.time = 0;
	}
	if (entry.incoming)
	{
		entry.uri = ExtractNumberFromUri(entry.uri.c_str()).c_str();
	}
	// trying to extract number from PAI URI for any call
	entry.paiUri = ExtractNumberFromUri(entry.paiUri.c_str()).c_str();
	entry.lastScode = call.lastScode;
	entry.lastReplyLine = call.lastReplyLine;
	entry.recordFile = call.recordFile;
	entry.reason = call.sipReason;
	entry.accountId = call.accountId;
	return entry;
}

}	// namespace

void TfrmMain::Finalize(void)
{
	if (appFinalized)
		return;
	appFinalized = true;

	LOG("Finalizing...\n");

	tmrScript->Enabled = false;
	tmrScript2->Enabled = false;
	// Ua::Quit() processes messages while it waits for the user agent: no callbacks (history, call scripts,
	// commands to the stopping user agent), level meters or focus stealing at that time
	tmrCallbackPoll->Enabled = false;
	tmrLevel->Enabled = false;
	tmrKeepForeground->Enabled = false;

	// calls still active are closed by the user agent, but their "closed" callbacks are not processed any more:
	// history entries are made here (history is written below)
	{
		std::vector<unsigned int> uids = Calls::GetUids();
		for (unsigned int i=0; i<uids.size(); i++)
		{
			const Call *call = Calls::FindByUid(uids[i]);
			if (call == NULL)
				continue;
			History::Entry entry = MakeHistoryEntry(*call);
			if (entry.reason == "")
				entry.reason = "Application closed";
			history.AddEntry(entry);
		}
	}

	// presence is unpublished before the user agent stops (Ua::Quit follows Finalize), after scripts
	// are stopped (they could publish again); the short wait lets the request go out
	if (PublishWithdrawAll())
		Sleep(500);

	hotKeys.Unregister(Handle);

	PhoneInterface::Close();

	ScriptExec::BreakAllScripts();

	SIMPLE_Messages::CloseAllWindows();

	// inverting trackbars
	appSettings.uaConf.audioSoftVol.tx = trbarSoftvolMic->Max - trbarSoftvolMic->Position + trbarSoftvolMic->Min;
	appSettings.uaConf.audioSoftVol.rx = trbarSoftvolSpeaker->Max - trbarSoftvolSpeaker->Position + trbarSoftvolSpeaker->Min;
	appSettings.frmMain.bWindowMaximized = (this->WindowState == wsMaximized);
	if (!appSettings.frmMain.bWindowMaximized)
	{
		// width and height values are meaningless is window is maximized, storing only position
		appSettings.frmMain.iPosY = this->Top;
		appSettings.frmMain.iPosX = this->Left;
	}

	appSettings.frmContactPopup.iPosX = frmContactPopup->Left;
	appSettings.frmContactPopup.iPosY = frmContactPopup->Top;
	appSettings.frmContactPopup.iWidth = frmContactPopup->Width;
	appSettings.frmContactPopup.iHeight = frmContactPopup->Height;

	appSettings.history.listColumnWidths = frmHistory->GetColumnWidths();

	appSettings.logging.windowWidth = frmLog->Width;
	appSettings.logging.windowHeight = frmLog->Height;

	if (appSettings.Write(Paths::GetConfig()) != 0)
	{
		LOG("Failed to write main configuration\n");
	}
	if (appSettings.history.noStoreToFile == false)
	{
		history.Write();
    }

	frmContactPopup->Close();
	if (frmContactPopup->isNoteModified() && !appSettings.Contacts.storeNoteInSeparateFile)
	{
		contacts.Write();
	}

	// no need to write buttons configuration here

	ScriptExec::WaitWhileAnyRunning(2000);
}

//---------------------------------------------------------------------------
void __fastcall TfrmMain::actShowAboutExecute(TObject *Sender)
{
	if (frmAbout == NULL)
		Application->CreateForm(__classid(TfrmAbout), &frmAbout);
	frmAbout->ShowModal();
}
//---------------------------------------------------------------------------

void __fastcall TfrmMain::actShowSettingsExecute(TObject *Sender)
{
	Settings prev = appSettings;	// keep track what is changed
	if (frmSettings == NULL)
	{
		Application->CreateForm(__classid(TfrmSettings), &frmSettings);
	}
	frmSettings->ShowModal();
	appSettings.UpdateFromText(Branding::fixedSettings);	// not checking status: this may fail, resource may be empty
	UpdateSettings(prev);
}
//---------------------------------------------------------------------------

int TfrmMain::UpdateSettingsFromJson(AnsiString json)
{
	Settings prev = appSettings;	// keep track what is changed
	int status = appSettings.UpdateFromText(json);
	if (status != 0)
		return status;
	appSettings.UpdateFromText(Branding::fixedSettings);	// not checking status: this may fail, resource may be empty
	UpdateSettings(prev);
	return status;
}

void TfrmMain::UpdateAutostart(void)
{
	// entry name based on executable name: copies of the application
	// with different names (e.g. separate profiles) have separate entries
	AnsiString name = ExtractFileName(ChangeFileExt(Application->ExeName, ""));
	AnsiString command = "\"" + Application->ExeName + "\"";
	bool registered = Autostart::IsEnabled(name, command);

	if (appSettings.frmMain.bAutostart)
	{
		// also fixes stale entry if executable was moved
		if (!registered && !Autostart::Enable(name, command))
		{
			LOG("Failed to register application for autostart\n");
		}
	}
	else if (registered)
	{
		// removing only entry that points to this executable
		if (!Autostart::Disable(name))
		{
			LOG("Failed to remove autostart registration\n");
		}
	}
}

void TfrmMain::UpdateSettings(const Settings &prev)
{
	// accounts that were disabled: their published presence is removed first
	for (unsigned int i = 0; i < prev.uaConf.accounts.size() && i < appSettings.uaConf.accounts.size(); i++)
	{
		if (prev.uaConf.accounts[i].enabled && !appSettings.uaConf.accounts[i].enabled)
			PublishWithdraw(i);
	}
	UpdateRegistrationStatus();
	UpdateAccountButtons();
	UpdateSize();
	UpdateAutostart();
	if (appSettings.frmMain.bKioskMode)
	{
		SetKioskMode(appSettings.frmMain.bKioskMode);
	}	
	if (prev.dialpad != appSettings.dialpad)
	{
		UpdateDialpad();
	}
	btnSpeedDialPanel->Visible = !appSettings.frmMain.bHideSpeedDialToggleButton;
	if (prev.frmMain.bSpeedDialPopupMenu != appSettings.frmMain.bSpeedDialPopupMenu)
	{
		buttons.UseContextMenu(appSettings.frmMain.bSpeedDialPopupMenu);
	}
	if (prev.Translation.language != appSettings.Translation.language)
	{
		LoadTranslation();
	}

	// modify application title and main window caption only if config changes,
	// allowing to keep text set by Lua API or other methods
	if ((prev.frmMain.bUseCustomApplicationTitle != appSettings.frmMain.bUseCustomApplicationTitle) ||
		(appSettings.frmMain.bUseCustomApplicationTitle && (prev.frmMain.customApplicationTitle != appSettings.frmMain.customApplicationTitle)))
	{
		if (appSettings.frmMain.bUseCustomApplicationTitle)
		{
			Application->Title = appSettings.frmMain.customApplicationTitle;
		}
		else
		{
			Application->Title = Branding::appName;
		}
	}
	if ((prev.frmMain.bUseCustomCaption != appSettings.frmMain.bUseCustomCaption) ||
		(appSettings.frmMain.bUseCustomCaption && (prev.frmMain.customCaption != appSettings.frmMain.customCaption)))
	{
		if (appSettings.frmMain.bUseCustomCaption)
		{
			this->Caption = appSettings.frmMain.customCaption;
		}
		else
		{
			this->Caption = Branding::appName;
		}
	}

	if (appSettings.uaConf.sip.disableUserAgent != uaDisabled)
	{
		SetStatus(uaDisabled ? "Restart application to enable SIP user agent" : "Restart application to disable SIP user agent");
	}
	else if (!uaDisabled && appSettings.uaConf != prev.uaConf)
	{
		SetStatus("Restarting UA...");
		Ua::Instance().Restart();
	}
	UA->UpdateVolume();
	if (appSettings.uaConf.logMessages != prev.uaConf.logMessages ||
        appSettings.uaConf.logMessagesOnlyFirstLine != prev.uaConf.logMessagesOnlyFirstLine)
	{
		UA->SetMsgLogging(appSettings.uaConf.logMessages, appSettings.uaConf.logMessagesOnlyFirstLine);
	}
	if (appSettings.logging.logAubuf != prev.logging.logAubuf)
	{
    	UA->SetAubufLogging(appSettings.logging.logAubuf);
	}
	if (appSettings.frmMain.bKioskMode != prev.frmMain.bKioskMode)
	{
		SetKioskMode(appSettings.frmMain.bKioskMode);
	}
	if (!appSettings.frmMain.bKioskMode)
	{
		StatusBar->Visible = !appSettings.frmMain.bHideStatusBar;
		this->Menu = appSettings.frmMain.bHideMainMenu ? NULL : MainMenu;
		this->BorderStyle = appSettings.frmMain.bBorderless ? bsNone : bsSingle;
	}
	if (appSettings.frmMain.bHideMouseCursor)
	{
		Screen->Cursor = crNone;
	}
	else
	{
		Screen->Cursor = crDefault;
	}
	tsDialpad->Visible = !appSettings.frmMain.bHideDialpad;
	tsDialpad->TabVisible = !appSettings.frmMain.bHideDialpad;
	pnlCallControls->Visible = !appSettings.frmMain.bHideCallPanel;
	btnMakeCall->Visible = !appSettings.frmMain.bHideMakeCallButton;
	btnHangup->Visible = !appSettings.frmMain.bHideHangupButton;
	pnlMain->Visible = !appSettings.frmMain.bHideMainPanel;
	// enable/disable popup menu
	for (int i=0; i<ARRAY_SIZE(frmButtonContainers); i++) {
		TfrmButtonContainer *& container = frmButtonContainers[i];
		if (container)
		{
			container->UpdatePopupSettings();
		}
	}
	if (appSettings.frmMain.bAlwaysOnTop)
		this->FormStyle = fsStayOnTop;
	else
		this->FormStyle = fsNormal;
	UpdateKeepForegroundTimer();
	SetMainWindowLayout(appSettings.frmMain.layout);
	if (appSettings.frmMain.dialComboboxOrder != prev.frmMain.dialComboboxOrder)
	{
		UpdateCallHistory();
	}
	UpdateLogConfig();
	frmLog->SetLogLinesLimit(appSettings.logging.maxUiLogLines);
	if (frmLog->Visible)
	{
    	frmLog->UpdateUi();
	}

	if (prev.hotKeyConf != appSettings.hotKeyConf)
	{
		RegisterGlobalHotKeys();
	}
	if (prev.Contacts.file != appSettings.Contacts.file)
	{
		UpdateContactsFile();
	}
	frmContacts->FilterUsingNote(appSettings.Contacts.filterUsingNote);
	frmContacts->StoreNoteInSeparateFile(appSettings.Contacts.storeNoteInSeparateFile);

	if (prev.history != appSettings.history)
	{
		frmHistory->UpdateConf(prev.history);
	}

	UpdateBitmaps();
	/** \todo bug? use prev settings */
	frmTrayNotifier->ScaleBy(100, appSettings.trayNotifier.scalingPct);
	frmTrayNotifier->ScaleBy(appSettings.trayNotifier.scalingPct, 100);
	frmTrayNotifier->Width = appSettings.trayNotifier.iWidth * appSettings.trayNotifier.scalingPct / 100;
	frmTrayNotifier->Height = appSettings.trayNotifier.iHeight * appSettings.trayNotifier.scalingPct / 100;
	buttons.RepositionTrayNotifierButtons();	// ScaleBy() above also rescales the tray notifier's custom button container (and its buttons) recursively - undo that, they already scale themselves

	buttons.SetSaveAllSettings(appSettings.frmSpeedDial.saveAllSettings);

	miSettings->Visible = !appSettings.frmMain.bHideSettings;
	miView->Visible = !appSettings.frmMain.bHideView;
	miTools->Visible = !appSettings.frmMain.bHideTools;
	miHelp->Visible = !appSettings.frmMain.bHideHelp;
	miMessages->Visible = appSettings.uaConf.messages.enabled;
	miSeparatorMessages->Visible = appSettings.uaConf.messages.enabled;

	PhoneInterface::SetCfg(appSettings.phoneConf);

	tmrScript->Interval = appSettings.Scripts.timer;
	tmrScript->Enabled = true;

	tmrScript2->Interval = appSettings.Scripts.timer2;
	tmrScript2->Enabled = true;

	if (appSettings.Write(Paths::GetConfig()) != 0)
	{
		LOG("Failed to write main configuration\n");
	}
	if (frmButtonContainers[BUTTON_CONTAINER_MAIN])
	{
		// border style / window state may have changed
		frmButtonContainers[BUTTON_CONTAINER_MAIN]->UpdateWindowShape();
	}
}

int TfrmMain::UpdateButtonsFromJson(AnsiString json)
{
	std::vector<ButtonConf> prevConf = buttons.btnConf;
	int status = buttons.ReadFromString(json);
	if (status != 0)
	{
		return status;
	}
	bool changed = false;
	bool restartUa = false;
	for (unsigned int i=0; i<buttons.btnConf.size(); i++)
	{
		const ButtonConf &conf = buttons.btnConf[i];
		const ButtonConf &prev = prevConf[i];
		if (conf != prev)
		{
			changed = true;
			if (conf.UaRestartNeeded(prev))
				restartUa = true;
			buttons.SetConfig(i, conf);
		}
	}
	if (changed)
	{
		int status = buttons.Write();
		if (status != 0)
		{
        	LOG("Failed to write button configuration!\n");
		}
		Calls::OnButtonConfigChange();
	}
	if (restartUa)
	{
		buttons.UpdateContacts(appSettings.uaConf.contacts);
		Ua::Instance().Restart();
	}
	return 0;
}

int TfrmMain::UpdateButtonFromJson(unsigned int btnId, AnsiString json)
{
	if (btnId >= buttons.btnConf.size())
		return -1;
	const ButtonConf prev = buttons.btnConf[btnId];
	ButtonConf &conf = buttons.btnConf[btnId];
	if (conf.FromText(json.c_str()))
		return -2;

	if (conf != prev)
	{
		buttons.SetConfig(btnId, conf);
		int status = buttons.Write();
		if (status != 0)
		{
			LOG("Failed to write button configuration!\n");
		}
		Calls::OnButtonConfigChange();
		if (conf.UaRestartNeeded(prev))
		{
			buttons.UpdateContacts(appSettings.uaConf.contacts);
			Ua::Instance().Restart();
		}
	}
	return 0;
}

/** Plugins requesting autoload are enabled once (first time seen); the user can disable them later in settings */
void TfrmMain::ApplyPluginAutoload(void)
{
	std::vector<AnsiString> names;
	PhoneInterface::GetAutoloadDlls(names);
	bool changed = false;
	for (size_t i = 0; i < names.size(); i++)
	{
		const std::string key = names[i].LowerCase().c_str();
		bool offered = false;
		for (size_t k = 0; k < appSettings.phoneAutoloadOffered.size(); k++)
		{
			if (appSettings.phoneAutoloadOffered[k] == key)
				offered = true;
		}
		if (offered)
			continue;
		appSettings.phoneAutoloadOffered.push_back(key);
		changed = true;
		bool enabled = false;
		for (std::list<PhoneConf>::const_iterator it = appSettings.phoneConf.begin(); it != appSettings.phoneConf.end(); ++it)
		{
			if (it->dllName.LowerCase() == names[i].LowerCase())
				enabled = true;
		}
		if (!enabled)
		{
			PhoneConf conf;
			conf.dllName = names[i];
			appSettings.phoneConf.push_back(conf);
			LOG("Plugin %s requests autoload: enabled (it can be disabled in Settings / Plugins)\n", names[i].c_str());
		}
	}
	if (changed && appSettings.Write(Paths::GetConfig()) != 0)
		LOG("Failed to save settings after plugin autoload\n");
}

void __fastcall TfrmMain::FormDestroy(TObject *Sender)
{
	PhoneInterface::mainPageControl = NULL;	// plugin pages are destroyed together with the page control
#ifdef USE_VIDEO
	// before CLog is destroyed: Shutdown logs when it stops a running dump
	VideoRawDump::Shutdown();	// closes a running raw dump file
#endif
	UA->Destroy();
	UA_CB->Destroy();
	buttons.Destroy();
	CLog::Instance()->Destroy();
}
//---------------------------------------------------------------------------

void __fastcall TfrmMain::actShowLogExecute(TObject *Sender)
{
	if (!frmLog->Visible)
		frmLog->Show();
	frmLog->WindowState = wsNormal;
	frmLog->BringToFront();
}
//---------------------------------------------------------------------------

void __fastcall TfrmMain::tmrStartupTimer(TObject *Sender)
{
	tmrStartup->Enabled = false;

	// make sure window position is not outside of available monitors
	OnRestore(NULL);

	frmLog->SetLogLinesLimit(appSettings.logging.maxUiLogLines);

	edTransfer->Enabled = true;
	edTransfer->Text = asTransferHint;
	edTransfer->Hint = asTransferHint;

    frmTrayNotifier->Caption = Branding::appName;
	frmTrayNotifier->OnHangup = Hangup;
	frmTrayNotifier->OnAnswer = Answer;
	frmTrayNotifier->ScaleBy(appSettings.trayNotifier.scalingPct, 100);
	frmTrayNotifier->Width = appSettings.trayNotifier.iWidth * appSettings.trayNotifier.scalingPct / 100;
	frmTrayNotifier->Height = appSettings.trayNotifier.iHeight * appSettings.trayNotifier.scalingPct / 100;
	buttons.RepositionTrayNotifierButtons();	// ScaleBy() above also rescales the tray notifier's custom button container (and its buttons) recursively - undo that, they already scale themselves

	buttons.SetSaveAllSettings(appSettings.frmSpeedDial.saveAllSettings);

	if (appSettings.frmMain.bShowSettingsIfAccountSettingIsHidden)
	{
		for (unsigned int i=0; i<appSettings.uaConf.accounts.size(); i++)
		{
			if (appSettings.uaConf.accounts[i].isAnySettingHidden())
			{
				actShowSettingsExecute(NULL);
				break;
			}
		}
	}

    PortaudioLockInit();

	uaDisabled = appSettings.uaConf.sip.disableUserAgent;
	if (uaDisabled)
	{
		LOG("SIP user agent is disabled in settings\n");
		SetStatus("SIP user agent disabled");
	}
	else
	{
		Ua::Instance().Start();
		SetStatus("Initializing...");
	}

	//LOG("Registering hotkeys...\n");
	RegisterGlobalHotKeys();

	FocusCbCallUri();

	AnsiString dir = Paths::GetProfileDir();
	PhoneInterface::callbackKey = OnPhoneKey;
	PhoneInterface::callbackPagingTx = OnPhonePagingTx;
	PhoneInterface::callbackClearDial = OnPhoneClearDial;
	PhoneInterface::callbackRedial = Redial;
	PhoneInterface::callbackGetNumberDescription = OnGetNumberDescription;
	PhoneInterface::callbackGetCalls = OnPluginGetCalls;
	PhoneInterface::callbackResolvedName = OnPluginResolvedName;
	PhoneInterface::callbackMakeCall = OnPluginMakeCall;
	PhoneInterface::callbackAnswer = OnPluginAnswer;
	PhoneInterface::callbackHangup = OnPluginHangup;
	PhoneInterface::callbackRunScriptContext = RunScript2;
	PhoneInterface::callbackSetKeepForeground = OnPluginSetKeepForeground;
	UpdateKeepForegroundTimer();
	PluginV2Methods::SetCallbackStartRecording(StartRecording);
	PluginV2Methods::SetCallbackPagingTx(OnPluginPagingTx);
#ifdef USE_VIDEO
	VideoRawDump::Init();	// video decoder hook, before any video call
#endif
	ScriptExec::onSetCurrentAccount = SetCurrentAccount;
	ScriptExec::onCallOnAccount = MakeCallOnAccount;
	ScriptExec::onStartStream = StartStream;
	PluginV2Methods::SetCallbackSetCurrentAccount(SetCurrentAccount);
	PluginV2Methods::SetCallbackUpdateAutoAnswer(UpdateAutoAnswer);
	// account selection: tray menu and status bar click
	miTrayAccount = new TMenuItem(popupTray);
	miTrayAccount->Visible = false;
	popupTray->Items->Insert(0, miTrayAccount);
	miTrayAccountSeparator = new TMenuItem(popupTray);
	miTrayAccountSeparator->Caption = "-";
	miTrayAccountSeparator->Visible = false;
	popupTray->Items->Insert(1, miTrayAccountSeparator);
	popupTray->OnPopup = popupTrayPopup;
	popupAccount = new TPopupMenu(this);
	StatusBar->OnMouseUp = StatusBarMouseUp;
	PhoneInterface::trayPopupMenu = popupTray;
	PhoneInterface::mainPageControl = pcMain;

	PhoneInterface::EnumerateDlls(dir + "\\phone");
	ApplyPluginAutoload();
	PublishRestore();		// before plugins start (they read the presence)
	PhoneInterface::UpdateProfileDir(dir);
	PhoneInterface::SetCfg(appSettings.phoneConf);
	PhoneInterface::UpdateRegistrationState(0, Callback::REG_STATE_UNREGISTER_OK);
	PhoneInterface::UpdateCallState(0, "");
	PhoneInterface::UpdatePagingTxState(0);	

	if (appSettings.Scripts.onStartup != "")
	{
		AnsiString asScriptFile;
		bool handled = true;
		asScriptFile.sprintf("%s\\scripts\\%s", Paths::GetProfileDir().c_str(), appSettings.Scripts.onStartup.c_str());
		RunScriptFile(SCRIPT_SRC_ON_STARTUP, -1, asScriptFile.c_str(), handled);
	}

	tmrScript->Interval = appSettings.Scripts.timer;
	tmrScript->Enabled = true;

	tmrScript2->Interval = appSettings.Scripts.timer2;
	tmrScript2->Enabled = true;

	if (appSettings.logging.showWindowAtStartup)
		frmLog->Show();
}
//---------------------------------------------------------------------------

void TfrmMain::RegisterGlobalHotKeys(void)
{
	int rc = hotKeys.RegisterGlobal(appSettings.hotKeyConf, Handle);
	if (rc > 0)
	{
		AnsiString msg;
		msg.sprintf("Failed to register %d global hotkey(s), see log for details", rc);
		MessageBox(this->Handle, msg.c_str(), this->Caption.c_str(), MB_ICONINFORMATION);
	}
}

void TfrmMain::UpdateCallHistory(void)
{
	const std::deque<History::Entry>& entries = history.GetEntries();
	std::set<std::string> numbers;
	std::vector<std::string> numbersByDate;
	enum { COMBOBOX_ITEM_LIMIT = 25 };
	for (unsigned int i=0; i<std::min(100u, entries.size()); i++)
	{
		const History::Entry &entry = entries[i];
		// add only outgoing calls (not RTP streams)
		if (entry.incoming == false && entry.stream == false)
		{
			if (appSettings.frmMain.dialComboboxOrder == Settings::_frmMain::DialComboboxOrderByNumber)
			{
				if (numbers.find(entry.uri.c_str()) == numbers.end())
				{
					numbers.insert(entry.uri.c_str());
					if (numbers.size() >= COMBOBOX_ITEM_LIMIT)
						break;
				}
			}
			else if (appSettings.frmMain.dialComboboxOrder == Settings::_frmMain::DialComboboxOrderByTime)
			{
			#pragma warn -8091	// incorrectly issued by BDS2006
				std::vector<std::string>::iterator iter = std::find(numbersByDate.begin(), numbersByDate.end(), entry.uri.c_str());
			#pragma warn .8091
				if (iter == numbersByDate.end()) {
					numbersByDate.push_back(entry.uri.c_str());
					if (numbersByDate.size() >= COMBOBOX_ITEM_LIMIT)
						break;
				}
			}
			else
			{
				assert(!"Unhandled dialCombobox sorting order!");
			}
		}
	}
	cbCallURI->Items->Clear();
	if (appSettings.frmMain.dialComboboxOrder == Settings::_frmMain::DialComboboxOrderByNumber)
	{
		std::set<std::string>::iterator iter;
		for (iter = numbers.begin(); iter != numbers.end(); ++iter)
		{
			cbCallURI->Items->Add(iter->c_str());
		}
	}
	else if (appSettings.frmMain.dialComboboxOrder == Settings::_frmMain::DialComboboxOrderByTime)
	{
		for (unsigned int i=0; i<numbersByDate.size(); i++)
		{
        	cbCallURI->Items->Add(numbersByDate[i].c_str());
		}
	}
	else
	{
		assert(!"Unhandled dialCombobox sorting order!");
	}
}

/** Call state description, with account name if multiple accounts are enabled */
AnsiString TfrmMain::GetCallStateText(const Call *call)
{
	AnsiString text = call->getStateTranslatedDescription();
	AnsiString account = appSettings.GetAccountCallDisplayText(call->accountId);
	if (account != "")
		text.cat_sprintf(" [%s]", account.c_str());
	return text;
}

void TfrmMain::ShowTrayNotifier(unsigned int callUid, AnsiString description, AnsiString uri, bool incoming)
{
	Call *call = Calls::FindByUid(callUid);
	if (call)
	{
		AnsiString account = appSettings.GetAccountCallDisplayText(call->accountId);
		if (account != "")
			uri.cat_sprintf(" [%s]", account.c_str());
	}
	frmTrayNotifier->SetData(callUid, description, uri, incoming);
	frmTrayNotifier->ShowWithoutFocus();
}

void TfrmMain::HideTrayNotifier(void)
{
	frmTrayNotifier->HideWindow();
}

void __fastcall TfrmMain::btnMakeCallClick(TObject *Sender)
{
	const Call* call = Calls::GetCurrentCall();
	if (call == NULL || call->isStream)
	{
		AnsiString target = cbCallURI->Text.Trim();
		if (target != "")
		{
			unsigned int callUid;
			MakeCall(target, callUid);
		}
	}
	else if (call->incoming)
	{
		Answer(call->uid);
	}
}
//---------------------------------------------------------------------------

int TfrmMain::MakeCall(AnsiString target, unsigned int &callUid)
{
	return MakeCallEx(target, "", callUid);
}

int TfrmMain::MakeCallOnAccount(AnsiString target, unsigned int &callUid, int accountId)
{
	return MakeCallEx(target, "", callUid, accountId);
}

int TfrmMain::MakeCallEx(AnsiString target, AnsiString extraHeaderLines, unsigned int &callUid, int accountId)
{
	if (uaDisabled)
	{
		LOG("Cannot make call: SIP user agent is disabled\n");
		return -1;
	}
	if (appState == Callback::APP_INIT_FAILED || appState == Callback::APP_START_FAILED)
	{
        LOG("Cannot make call: app not started properly\n");
		return -1;
	}

	Call* newCall = Calls::Alloc();
	Call& call = *newCall;

	callUid = call.uid;
	call.timestamp = Now();
	call.incoming = false;
	call.uri = target;
	call.initialTarget = call.uri;
	call.dialString = cbCallURI->Text;
	call.extraHeaderLines = extraHeaderLines;
	if (accountId < 0)
	{
		// account not specified: use account assigned to contact in phonebook (if any)
		Contacts::Entry *entry = contacts.GetEntry(CleanUri(target));
		if (entry && entry->accountId >= 0)
		{
			accountId = entry->accountId;
		}
	}
	if (accountId < 0 || accountId >= (int)appSettings.uaConf.accounts.size() ||
		!appSettings.uaConf.accounts[accountId].enabled)
	{
		accountId = appSettings.GetCurrentAccountId();
	}
	call.accountId = accountId;
	call.SetInitialState(Callback::CALL_STATE_OUTGOING);

	int btnId;
	if (Calls::AssignLineButton(newCall, true, btnId) != 0)
	{
		Calls::RemoveByUid(newCall->uid);
		return -1;
	}

	if (appSettings.frmMain.bShowWhenMakingCall)
	{
		ApplicationShow(true);	///< \todo Focused / not focused setting
	}

	if (appSettings.Scripts.onMakeCall != "")
	{
		AnsiString asScriptFile;
		bool handled = false;
		asScriptFile.sprintf("%s\\scripts\\%s", Paths::GetProfileDir().c_str(), appSettings.Scripts.onMakeCall.c_str());
		// this script may change initial target implementing SIP originate function
		RunScriptFile(SCRIPT_SRC_ON_MAKING_CALL, call.uid, asScriptFile.c_str(), handled);
		if (handled)
		{
			return 0;
		}
	}

	UaSetSelfviewParentHandle(GetSelfviewParentHandle());
	call.displayParentHandle = GetDisplayParentHandle();
	AnsiString headers = appSettings.Calls.extraHeaderLines;
	if (call.extraHeaderLines != "")
	{
		if (headers != "" && headers.SubString(headers.Length() - 1, 2) != "\r\n")
			headers += "\r\n";
		headers += call.extraHeaderLines;
	}
	UA->Call(call.accountId, call.uid, call.initialTarget, headers, appSettings.video.enabled, call.displayParentHandle);
	return 0;	
}

void __fastcall TfrmMain::btnHangupClick(TObject *Sender)
{
	const Call* call = Calls::GetCurrentCall();
	if (call)
	{
		Hangup(call->uid);
	}
	else if (pagingTx.active && !Calls::HasLineButtons())
	{
		// single-call configuration: the only stream; with LINE buttons streams are hung up one by one (selected LINE)
		UA->Hangup(Call::INVALID_UID, 200, "");
	}
}
//---------------------------------------------------------------------------

void TfrmMain::Hangup(unsigned int callUid, int sipCode, AnsiString reason)
{
	Call *c = Calls::FindByUid(callUid);
	if (c == NULL)
		return;
	c->disconnecting = true;
	if (c->connected)
	{
		c->sipReason = "Local hangup";
	}
	else
	{
		c->sipReason.sprintf("Local hangup, %d / %s", sipCode, reason.c_str());
	}
	UA->Hangup(callUid, sipCode, reason);
}

void TfrmMain::Answer(unsigned int callUid)
{
	Call *call = Calls::FindByUid(callUid);
	if (call == NULL)
		return;
	if (call->incoming)
	{
		UaSetSelfviewParentHandle(GetSelfviewParentHandle());
		call->displayParentHandle = GetDisplayParentHandle();
		UA->Answer(callUid, "", "", appSettings.video.enabled, call->displayParentHandle);
		if (appSettings.frmMain.bShowWhenAnsweringCall)
		{
			if (!Visible)
			{
                ToggleVisibility();
			}
		}
		if (appSettings.trayNotifier.hideWhenAnsweringCall)
		{
			frmTrayNotifier->HideWindow();
        }
	}
	else
	{
    	LOG("Answer: call with UID = %u is not in incoming state, current state = %d\n", callUid, static_cast<int>(call->GetState()));
	}
}

std::string TfrmMain::OnGetDial(void)
{
	return cbCallURI->Text.c_str();
}

void TfrmMain::OnSetDial(std::string number)
{
	cbCallURI->Text = number.c_str();
}

int TfrmMain::OnGetStreamingState(void)
{
	return pagingTx.state;
}

int TfrmMain::OnGetRegistrationState(int accountId)
{
	if (accountId < 0)
		accountId = appSettings.GetCurrentAccountId();
	std::map<int, Registration>::iterator it = registrations.find(accountId);
	if (it == registrations.end())
		return Callback::REG_STATE_UNREGISTER_OK;
	return it->second.state;
}

/** Set account used by default for outgoing calls */
void TfrmMain::SetCurrentAccount(int accountId)
{
	const std::vector<UaConf::Account> &accounts = appSettings.uaConf.accounts;
	if (accountId < 0 || accountId >= (int)accounts.size())
	{
		LOG("SetCurrentAccount: invalid account id %d\n", accountId);
		return;
	}
	if (!accounts[accountId].enabled)
	{
		LOG("SetCurrentAccount: account #%d is disabled\n", accountId + 1);
		return;
	}
	appSettings.currentAccountId = accountId;
	LOG("Current account: #%d\n", accountId + 1);
	UpdateRegistrationStatus();
	UpdateAccountButtons();
}

/** Registration state of account as short text (menus, hints) */
AnsiString TfrmMain::GetAccountStateText(int accountId)
{
	const std::vector<UaConf::Account> &accounts = appSettings.uaConf.accounts;
	if (accountId < 0 || accountId >= (int)accounts.size())
		return "";
	const UaConf::Account &acc = accounts[accountId];
	if (!acc.enabled)
		return Translate2("TfrmMain.accountDisabled", "Disabled");
	if (acc.reg_expires == 0)
		return Translate2("TfrmMain.noRegistration", "No registration");
	const Registration &reg = registrations[accountId];
	if (!reg.known)
		return Translate2("TfrmMain.registering", "Registering...");
	return Callback::GetRegStateTranslatedDescription(static_cast<Callback::reg_state_e>(reg.state));
}

/** Status bar hint with state of all accounts; error icon if any account failed to register */
void TfrmMain::UpdateAccountsHint(void)
{
	const std::vector<UaConf::Account> &accounts = appSettings.uaConf.accounts;
	AnsiString hint;
	bool failed = false;
	for (unsigned int i=0; i<accounts.size(); i++)
	{
		const UaConf::Account &acc = accounts[i];
		if (acc.enabled && acc.reg_expires != 0)
		{
			const Registration &reg = registrations[i];
			if (reg.known && reg.state == Callback::REG_STATE_REGISTER_FAIL)
				failed = true;
		}
		if (accounts.size() > 1)
		{
			if (hint != "")
				hint += "\r\n";
			hint.cat_sprintf("%s: %s", appSettings.GetAccountDescription(i).c_str(), GetAccountStateText(i).c_str());
		}
	}
	SetErrorIcon(failed);
	StatusBar->Hint = hint;
	StatusBar->ShowHint = (hint != "");
}

/** Fill menu with list of accounts (radio items, selecting current account) */
void TfrmMain::FillAccountMenu(TMenuItem *parent)
{
	parent->Clear();
	const std::vector<UaConf::Account> &accounts = appSettings.uaConf.accounts;
	int current = appSettings.GetCurrentAccountId();
	for (unsigned int i=0; i<accounts.size(); i++)
	{
		TMenuItem *item = new TMenuItem(parent);
		AnsiString caption = appSettings.GetAccountDescription(i) + " - " + GetAccountStateText(i);
		item->Caption = StringReplace(caption, "&", "&&", TReplaceFlags() << rfReplaceAll);
		item->Tag = i;
		item->RadioItem = true;
		item->GroupIndex = 1;
		item->Checked = ((int)i == current);
		item->Enabled = accounts[i].enabled;
		item->OnClick = miAccountClick;
		parent->Add(item);
	}
}

void __fastcall TfrmMain::miAccountClick(TObject *Sender)
{
	TMenuItem *item = dynamic_cast<TMenuItem*>(Sender);
	if (item)
	{
		SetCurrentAccount(item->Tag);
	}
}

void __fastcall TfrmMain::popupTrayPopup(TObject *Sender)
{
	bool multipleAccounts = (appSettings.uaConf.accounts.size() > 1);
	miTrayAccount->Visible = multipleAccounts;
	miTrayAccountSeparator->Visible = multipleAccounts;
	if (multipleAccounts)
	{
		miTrayAccount->Caption = Translate2("TfrmMain.miTrayAccount", "Account");
		FillAccountMenu(miTrayAccount);
	}
}

void __fastcall TfrmMain::StatusBarMouseUp(TObject *Sender, TMouseButton Button, TShiftState Shift, int X, int Y)
{
	if (appSettings.uaConf.accounts.size() <= 1)
		return;
	FillAccountMenu(popupAccount->Items);
	TPoint pt = StatusBar->ClientToScreen(TPoint(X, Y));
	popupAccount->Popup(pt.x, pt.y);
}

void TfrmMain::UpdateAccountButtons(void)
{
	int current = appSettings.GetCurrentAccountId();
	for (unsigned int i=0; i<appSettings.uaConf.accounts.size(); i++)
	{
		const UaConf::Account &acc = appSettings.uaConf.accounts[i];
		// account without registration (reg_expires = 0) is shown as available
		bool registered = acc.enabled &&
			(acc.reg_expires == 0 || registrations[i].state == Callback::REG_STATE_REGISTER_OK);
		buttons.UpdateAccountState(i, (int)i == current, registered, GetAccountStateText(i));
	}
}

/** Show registration state of current account in status bar */
void TfrmMain::UpdateRegistrationStatus(void)
{
	int accountId = appSettings.GetCurrentAccountId();
	const Registration &reg = registrations[accountId];
	Callback::reg_state_e state = static_cast<Callback::reg_state_e>(reg.state);
	UpdateAccountsHint();

	const std::vector<UaConf::Account> &accounts = appSettings.uaConf.accounts;
	if (accountId >= (int)accounts.size())
	{
		return;
	}
	const UaConf::Account &acc = accounts[accountId];

	AnsiString asRegText;
	if (acc.reg_expires == 0)
	{
		asRegText.cat_sprintf("%s %s@%s", Translate2("TfrmMain.noRegistration", "No registration").c_str(), acc.user.c_str(), acc.reg_server.c_str());
	}
	else if (!reg.known)
	{
		asRegText.cat_sprintf("%s %s@%s", Translate2("TfrmMain.registering", "Registering...").c_str(), acc.user.c_str(), acc.reg_server.c_str());
	}
	else
	{
		asRegText += Callback::GetRegStateTranslatedDescription(state);
		if (state != Callback::REG_STATE_UNREGISTERING &&
			state != Callback::REG_STATE_UNREGISTER_OK &&
			state != Callback::REG_STATE_UNREGISTER_FAIL)
			// skipping acc info for these states (current acc info may be different)
		{
			asRegText.cat_sprintf(" %s@%s", acc.user.c_str(), acc.reg_server.c_str());
			if (state != Callback::REG_STATE_REGISTER_OK)
			{
				if (reg.prm.Length() > 0)
				{
					// failure reason for registration error
					asRegText.cat_sprintf(" (%s)", reg.prm.c_str());
				}
			}
		}
	}
	SetStatus(asRegText);
}

void TfrmMain::OnSetTrayIcon(const char* file)
{
	if (file != NULL && file[0] != '\0' && trIcon)
	{
		useOwnTrayIcon = true;
		Graphics::TBitmap *bmp = new Graphics::TBitmap();
		try
		{
			bmp->LoadFromFile(Paths::GetFullImgName(file));
			imgListIcons->Clear();
			imgListIcons->Add(bmp, NULL);
			trIcon->SetIcon(imgListIcons, 0);
		}
		catch (...)
		{
			AnsiString msg;
			msg.sprintf("Failed to load icon bitmap (%s)", file);
			ShowMessage(msg);
		}
		delete bmp;
	}
}

void TfrmMain::OnSetKeepForeground(bool state)
{
	keepForegroundSuspendedByUi = !state;
	UpdateKeepForegroundTimer();
}

void TfrmMain::OnPluginSetKeepForeground(bool allowed)
{
	keepForegroundSuspendedByPlugin = !allowed;
	UpdateKeepForegroundTimer();
}

void TfrmMain::UpdateKeepForegroundTimer(void)
{
	tmrKeepForeground->Enabled = appSettings.frmMain.bKeepForeground &&
		!keepForegroundSuspendedByUi && !keepForegroundSuspendedByPlugin;
}

void __fastcall TfrmMain::tmrKeepForegroundTimer(TObject *Sender)
{
	// Screen->ActiveForm is NULL when other application is active; main window is disabled while modal dialog is shown
	if (!appSettings.frmMain.bKeepForeground || Screen->ActiveForm != NULL ||
		IsIconic(Application->Handle) || !Visible || !IsWindowEnabled(Handle))
		return;
	// empty input event allows SetForegroundWindow() to take focus from other application
	INPUT input;
	memset(&input, 0, sizeof(input));
	SendInput(1, &input, sizeof(input));
	SetForegroundWindow(Handle);
}

int TfrmMain::OnPluginSendMessageText(const char* dllName, const char* text)
{
	return PhoneInterface::SendMessageText(dllName, text);
}

int TfrmMain::OnPluginEnable(const char* dllName, bool state)
{
	bool changed = false;
	std::list<PhoneConf>::iterator iter;

	if (state)
	{
		for (iter = appSettings.phoneConf.begin(); iter != appSettings.phoneConf.end(); ++iter)
		{
			if (iter->dllName == dllName)
			{
				return -1;
			}
		}
		PhoneConf pconf;
		pconf.dllName = dllName;
		appSettings.phoneConf.push_back(pconf);
		changed = true;
	}
	else
	{
		for (iter = appSettings.phoneConf.begin(); iter != appSettings.phoneConf.end(); ++iter)
		{
			if (iter->dllName == dllName)
			{
				appSettings.phoneConf.erase(iter);
				changed = true;
				break;
			}
		}
	}

	if (changed)
	{
		PhoneInterface::SetCfg(appSettings.phoneConf);
		if (appSettings.Write(Paths::GetConfig()) != 0)
		{
			LOG("Failed to write main configuration\n");
		}
		return 0;
	}
	return -1;
}

int TfrmMain::OnRecordStart(unsigned int callUid, const char* file, int channels, int side, int fileFormat, unsigned int bitrate)
{
	if (appSettings.uaConf.recording.enabled == false)
	{
		LOG("OnRecordStart: recording is not enabled in configuration!\n");
		return -1;
	}
	Call *call = Calls::FindByUid(callUid);
	if (call == NULL)
	{
		LOG("OnRecordStart: call with UID %u not found\n", callUid);
		return -2;
	}
	if (call->connected == false && call->progress == false)
	{
		LOG("OnRecordStart: call %u with no active media\n", callUid);
		return -2;
	}
	UA->Record(callUid, file, channels, side, fileFormat, bitrate, appSettings.uaConf.recording.opusForceStereo);
	call->recordFile = file;
	call->recording = true;
	return 0;
}

void TfrmMain::MainMenuShow(bool state)
{
	this->Menu = (state)?(MainMenu):(NULL);
}

void TfrmMain::ApplicationShow(bool focused)
{
	if (focused)
	{
		if (!Visible)
		{
			ToggleVisibility();
		}
		else
		{
			Application->Restore();
			SetActiveWindow (Handle);
			SetForegroundWindow (Handle);
			SetWindowPos (Handle, HWND_TOP, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE);
		}
		BringToFront();
	}
	else
	{
        ShowWindow(Handle, SW_RESTORE);
		ShowWindow(Handle, SW_SHOWNOACTIVATE);
		SetWindowPos(Handle, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
		SetWindowPos(Handle, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
		//SetForegroundWindow(Handle);
		//SetWindowPos(Handle, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
		Visible = true;
	}
}

void TfrmMain::ApplicationHide(void)
{
	if (Visible)
	{
		ToggleVisibility();
	}
}

void TfrmMain::ApplicationClose(void)
{
	actExit->Execute();
}

void TfrmMain::SetMainWindowLayout(Settings::_frmMain::Layout layout)
{
	if (layout == Settings::_frmMain::LayoutCallControlsSeparate)
	{
		pnlCallControls->Parent = this;
		pcMain->Height = pnlMain->Height - pnlCallControls->Height;
		pcMain->Top = pnlCallControls->Top + pnlCallControls->Height;
		pnlDialpad->Height = tsDialpad->Height;
	}
	else if (layout == Settings::_frmMain::LayoutCallControlsInsideDialpad)
	{
		// call controls inside dialpad tab
		pnlCallControls->Parent = tsDialpad;
		pcMain->Height = pnlMain->Height;
		pcMain->Top = 0;
		pnlDialpad->Height = tsDialpad->Height - (pnlCallControls->Top + pnlCallControls->Height);
	}
}

void TfrmMain::UpdateSize(void)
{
	int iWidth, iHeight;
	int callPanelLeft, callPanelTop;
	int mainPanelLeft, mainPanelTop;
	if (appSettings.frmMain.bSpeedDialVisible)
	{
		iWidth = appSettings.frmMain.expandedWidth;
		iHeight = appSettings.frmMain.expandedHeight;
		callPanelLeft = appSettings.frmMain.expandedCallPanelLeft;
		callPanelTop = appSettings.frmMain.expandedCallPanelTop;
		mainPanelLeft = appSettings.frmMain.expandedMainPanelLeft;
		mainPanelTop = appSettings.frmMain.expandedMainPanelTop;
	}
	else
	{
		iWidth = appSettings.frmMain.collapsedWidth;
		iHeight = appSettings.frmMain.collapsedHeight;
		callPanelLeft = appSettings.frmMain.collapsedCallPanelLeft;
		callPanelTop = appSettings.frmMain.collapsedCallPanelTop;
		mainPanelLeft = appSettings.frmMain.collapsedMainPanelLeft;
		mainPanelTop = appSettings.frmMain.collapsedMainPanelTop;
	}
	iHeight = floor(iHeight * initialScaling + 0.5);
	iWidth = floor(iWidth * initialScaling + 0.5);
	if (appSettings.frmMain.bUseClientAreaSizes)
	{
		this->ClientWidth = iWidth;
		this->ClientHeight = iHeight;
	}
	else
	{
		this->Width = iWidth;
		this->Height = iHeight;
	}

	pnlCallControls->Left = callPanelLeft;
	pnlCallControls->Top = callPanelTop;
	pnlCallControls->Height = appSettings.frmMain.callPanelHeight;
	pnlMain->Left = mainPanelLeft;
	pnlMain->Top = mainPanelTop;
	pnlMain->Height = appSettings.frmMain.mainPanelHeight;
}

void TfrmMain::UpdateDialpad(void)
{
	const unsigned int *mc = appSettings.dialpad.meterColors;
	const TColor low = static_cast<TColor>(mc[DialpadConf::MC_LOW]);
	const TColor mid = static_cast<TColor>(mc[DialpadConf::MC_MID]);
	const TColor high = static_cast<TColor>(mc[DialpadConf::MC_HIGH]);
	const TColor peak = static_cast<TColor>(mc[DialpadConf::MC_PEAK]);
	const TColor track = static_cast<TColor>(mc[DialpadConf::MC_TRACK]);
	const TColor thumb = static_cast<TColor>(mc[DialpadConf::MC_THUMB]);
	trbarSoftvolMic->SetColors(low, mid, high, peak, track, thumb);
	trbarSoftvolSpeaker->SetColors(low, mid, high, peak, track, thumb);

	static float scale;
	static bool once = false;
	if (!once)
	{
		once = true;
		scale = static_cast<float>(appSettings.gui.scalingPct) / 100.0f;
	}

	{
		const DialpadConf::ElementConf &el = appSettings.dialpad.elements[DialpadConf::EL_ED_TRANSFER];
		edTransfer->Visible = el.visible;
		edTransfer->Left = el.left * scale;
		edTransfer->Top = el.top * scale;
		edTransfer->Width = el.width * scale;
		edTransfer->Height = el.height * scale;
	}
	{
		const DialpadConf::ElementConf &el = appSettings.dialpad.elements[DialpadConf::EL_TRBAR_MIC_VOLUME];
		trbarSoftvolMic->Visible = el.visible;
		trbarSoftvolMic->Left = el.left * scale;
		trbarSoftvolMic->Top = el.top * scale;
		trbarSoftvolMic->Width = el.width * scale;
		trbarSoftvolMic->Height = el.height * scale;
	}
	{
		const DialpadConf::ElementConf &el = appSettings.dialpad.elements[DialpadConf::EL_BTN_RESET_MIC_VOLUME];
		btnResetMicVolume->Visible = el.visible;
		btnResetMicVolume->Left = el.left * scale;
		btnResetMicVolume->Top = el.top * scale;
		btnResetMicVolume->Width = el.width * scale;
		btnResetMicVolume->Height = el.height * scale;
	}
	{
		const DialpadConf::ElementConf &el = appSettings.dialpad.elements[DialpadConf::EL_TRBAR_SPEAKER_VOLUME];
		trbarSoftvolSpeaker->Visible = el.visible;
		trbarSoftvolSpeaker->Left = el.left * scale;
		trbarSoftvolSpeaker->Top = el.top * scale;
		trbarSoftvolSpeaker->Width = el.width * scale;
		trbarSoftvolSpeaker->Height = el.height * scale;
	}
	{
		const DialpadConf::ElementConf &el = appSettings.dialpad.elements[DialpadConf::EL_BTN_RESET_SPEAKER_VOLUME];
		btnResetSpeakerVolume->Visible = el.visible;
		btnResetSpeakerVolume->Left = el.left * scale;
		btnResetSpeakerVolume->Top = el.top * scale;
		btnResetSpeakerVolume->Width = el.width * scale;
		btnResetSpeakerVolume->Height = el.height * scale;
	}
}

void TfrmMain::FocusCbCallUri(void)
{
	if (appSettings.frmMain.bHideCallPanel || (appSettings.frmMain.layout != 0 && appSettings.frmMain.bHideMainPanel) || !Visible)
		return;
	if (appSettings.frmMain.layout != 0 && pcMain->ActivePage != tsDialpad)
		return;
	cbCallURI->SetFocus();
}

void __fastcall TfrmMain::tmrCallbackPollTimer(TObject *Sender)
{
	PublishRefreshDue();
	// level meters run only while there is a call (see tmrLevelTimer)
	if (Calls::Count() > 0)
		tmrLevel->Enabled = true;

	{
		// update call duration time
		static int pollCnt = 0;
		pollCnt++;
		if ((pollCnt % 20) == 0)
		{
			Call *call = Calls::GetCurrentCall();
			if (call && call->connected)
			{
				unsigned int delta = SecondsBetween(Now(), call->timeTalkStart);
				AnsiString caption;
				caption.sprintf("%s, %02d:%02d", GetCallStateText(call).c_str(), delta/60, delta%60);
				lblCallState->Caption = caption;
			}
		}
	}

	if (appSettings.Contacts.checkIfFileUpdated)
	{
		static int pollCnt = 0;
		pollCnt++;
		unsigned int period = appSettings.Contacts.checkIfFileUpdatedPeriod * 1000 / tmrCallbackPoll->Interval;
		if (period < 100)
			period = 100;
		if (pollCnt > period)
		{
			pollCnt = 0;
			FILETIME ft;
			GetFileWriteTime(GetContactsFileName(), &ft);
			if (memcmp(&ft, &contacts.getFiletime(), sizeof(ft)))
			{
				LOG("Contacts file time stamp changed - reloading...\n");
				contacts.Read();
			}
		}
	}

	{
		static int pollCnt = 0;
		if (++pollCnt > 5)
		{
			pollCnt = 0;
			PhoneInterface::Poll();
		}
	}

	PollCallbackQueue();

	{
		static int pollCnt = 0;

		if ((appState == Callback::APP_INIT_FAILED || appState == Callback::APP_START_FAILED) && (!frmSettings || !frmSettings->Visible))
		{
			pollCnt++;
			unsigned int timeToRestart = std::min(appStartFailCount * 15, 600u);
			if (pollCnt > (timeToRestart * 1000 / tmrCallbackPoll->Interval))
			{
				pollCnt = 0;
				SetStatus("Restarting UA (after init error)...");
				LOG("Restarting UA (after init error), app start fail count = %u\n", appStartFailCount);
				Ua::Instance().Restart();
			}
		}
		else
		{
			pollCnt = 0;
		}
	}
}
//---------------------------------------------------------------------------

void TfrmMain::PollCallbackQueue(void)
{
	Callback cb;
	bool answered = false;
	if (UA_CB->GetCallback(cb) != 0)
	{
		return;
	}
	switch (cb.type)
	{
		case Callback::CALL_STATE:
		{
			LOG("Call [uid = %d] state changed to %s (%d)\n", cb.callUid, Callback::GetCallStateName(cb.state), static_cast<int>(cb.state));
			bool streamEvent = false;	// RTP stream: no effect on SIP call UI (hold/mute buttons, tray notifier)
			{
				const Call *c = Calls::FindByUid(cb.callUid);
				streamEvent = (c != NULL && c->isStream);
			}
			switch(cb.state)
			{
			case Callback::CALL_STATE_INCOMING: {
				// call structure was allocated earlier by UaMain thread
				Call *call = Calls::FindByUid(cb.callUid);
				assert(call);
				if (cb.accountId >= 0)
					call->accountId = cb.accountId;

				// before anything can reject the call: history entry is made from these fields when it is closed
				call->incoming = true;
				call->timestamp = Now();
				call->uri = cb.caller;
				call->peerName = GetPeerName(cb.callerName);
				call->recordFile = "";
				call->dtmfRxQueue.clear();
				call->paiPeerUri = cb.paiPeerUri;
				call->paiPeerName = GetPeerName(cb.paiPeerName);
				call->autoAnswerIntercom = false;
				call->initialRxInvite = cb.initialRxInvite;

                if (Calls::CountCalls() > 1)
				{
					const Settings::_Calls::AutoAnswerSecondCall &aa = appSettings.Calls.autoAnswerSecondCall;
					if (aa.enabled && aa.code >= 400)
					{
                        LOG("Auto-denying incoming call with code %d, reason %s (another call is active)\n", aa.code, aa.reason.c_str());
						call->disconnecting = true;
						call->lastScode = aa.code;
						call->lastReplyLine = aa.reason;
						UA->Hangup(cb.callUid, aa.code, aa.reason);
					}
				}

				int btnId;
				if (Calls::AssignLineButton(call, false, btnId) != 0)
				{
					LOG("Failed to assign LINE for incoming call %u, denying\n", cb.callUid);
					call->disconnecting = true;
					UA->Hangup(cb.callUid);
					return;
				}

				if (appSettings.uaConf.startAudioSourceAtCallStart)
				{
					UA->CallStartAudioExtraSource(call->uid);
				}

				// not for a call that is being rejected (second call auto-denied above)
				if (!call->disconnecting && (Calls::CountCalls() == 1 || appSettings.Calls.enableAutoAnswerEvenIfAnotherCallIsActive))
				{
					if (appSettings.uaConf.autoAnswerCallInfo && cb.callAnswerAfter >= 0)
					{
						LOG("Intercom/paging auto answer, answer-after = %d\n", cb.callAnswerAfter);
						call->autoAnswerCode = 200;
						call->autoAnswerIntercom = true;
						int time = cb.callAnswerAfter * 1000;
						if (time < appSettings.uaConf.autoAnswerCallInfoDelayMin)
						{
							time = appSettings.uaConf.autoAnswerCallInfoDelayMin;
						}
						if (time == 0)
						{
							AutoAnswer(*call);
							answered = true;
						}
						else
						{
							LOG("Delayed auto answer, time = %u ms\n", time);
							if (call->tmrAutoAnswer == NULL)
							{
								call->tmrAutoAnswer = new TTimer(NULL);
							}
							else
							{
								call->tmrAutoAnswer->Enabled = false;
							}
							call->tmrAutoAnswer->OnTimer = tmrAutoAnswerTimer;
							call->tmrAutoAnswer->Interval = time;
							call->tmrAutoAnswer->Enabled = true;
						}
					}
					else if (IsAutoAnswerEnabled(call->accountId))
					{
						int time = appSettings.uaConf.autoAnswerDelayMin;
						int delta = appSettings.uaConf.autoAnswerDelayMax - appSettings.uaConf.autoAnswerDelayMin + 1;
						unsigned int rand32 = (((unsigned int)rand()&0xFFFF)<<16) + (rand()&0xFFFF);
						if (delta)
						{
							time += rand32 % delta;
						}
						GetAutoAnswer(call->accountId, call->autoAnswerCode, call->autoAnswerReason);
						if (time == 0)
						{
							AutoAnswer(*call);
							answered = true;
						}
						else
						{
							LOG("Delayed auto answer, time = %u ms\n", time);
							if (call->tmrAutoAnswer == NULL)
							{
								call->tmrAutoAnswer = new TTimer(NULL);
							}
							else
							{
								call->tmrAutoAnswer->Enabled = false;
							}
							call->tmrAutoAnswer->OnTimer = tmrAutoAnswerTimer;
							call->tmrAutoAnswer->Interval = time;
							call->tmrAutoAnswer->Enabled = true;
						}
					}
				}
				if (!call->disconnecting)
				{
					// before notifier / history: names from providers' caches are applied immediately
					ResolveCallName(*call);
				}
				lastContactEntry = contacts.GetEntry(CleanUri(call->getPeerUri()));
				if (answered == false && muteRing == false && !call->disconnecting)
				{
					StartRing(*call, RingFile(cb.alertInfo,
						lastContactEntry ? lastContactEntry->ring : AnsiString()));
				}
				if (lastContactEntry)
				{
					if (appSettings.frmContactPopup.showOnIncoming)
					{
						if (lastContactEntry->note != "")
						{
							ShowContactPopup(lastContactEntry);
						}
					}
					if (appSettings.Contacts.openFileOnIncoming)
					{
						OpenContactFile(lastContactEntry);
					}
				}
				if (Calls::CountCalls() == 1)
				{
					PhoneInterface::UpdateCallState(1, ExtractNumberFromUri(call->getPeerUri()).c_str()); //CleanUri(cb.caller).c_str());
				}
				if (appSettings.HttpQuery.openMode == Settings::_HttpQuery::openAutomaticOnIncoming)
				{
					HttpQuery(call);
				}

				call->accessUrl = cb.accessUrl;
				call->accessUrlMode = cb.accessUrlMode;
				if (appSettings.SipAccessUrl.accessMode == Settings::_SipAccessUrl::accessModeAlwaysActive ||
					(appSettings.SipAccessUrl.accessMode == Settings::_SipAccessUrl::accessModeFromMsg && call->accessUrlMode == 2)) {
					AccessCallUrl(call);
				}

				break;
			}
			case Callback::CALL_STATE_OUTGOING: {
				AnsiString secondParty, secondPartyDesc;
				secondParty = GetClip(cb.caller, appSettings.Display.bUserOnlyClip);
				lastContactEntry = contacts.GetEntry(CleanUri(cb.caller));
				Call *call = Calls::FindByUid(cb.callUid);
				if (call)
				{
					AnsiString shortClip = GetClip(cb.caller, true);
					if (shortClip != "" && shortClip != call->uri)
					{
						// do not overwrite initial value set when making call
						call->uri = cb.caller;
					}
					call->recordFile = "";
				}
				if (lastContactEntry)
				{
					secondPartyDesc = lastContactEntry->description;
					if (appSettings.frmContactPopup.showOnOutgoing)
					{
						if (lastContactEntry->note != "")
						{
							ShowContactPopup(lastContactEntry);
						}
					}
					if (appSettings.Contacts.openFileOnOutgoing)
					{
						OpenContactFile(lastContactEntry);
					}
				}
				else
				{
					secondPartyDesc = GetPeerName(cb.callerName);
				}
				if (call)
				{
					ResolveCallName(*call);
					secondPartyDesc = GetCallDisplayName(*call);
				}

				if (Visible == false && appSettings.trayNotifier.showOnOutgoing)
				{
					if (call)
						ShowTrayNotifier(call->uid, secondPartyDesc, secondParty, call->incoming);
				}
				PhoneInterface::UpdateCallState(1, ExtractNumberFromUri(cb.caller).c_str()); // CleanUri(cb.caller).c_str());

				break;
			}
			case Callback::CALL_STATE_TRYING:
				break;
			case Callback::CALL_STATE_RINGING:
				break;
			case Callback::CALL_STATE_PROGRESS: {
				Call *call = Calls::FindByUid(cb.callUid);
				if (call)
				{
					call->progress = true;
					if (appSettings.uaConf.recording.enabled && call->recording == false && (appSettings.uaConf.recording.recStart == UaConf::RecordingCfg::RecStartCallEarly))
					{
						StartRecording(*call);
					}
				}
				break;
			}
			case Callback::CALL_STATE_ESTABLISHED: {
				Call *call = Calls::FindByUid(cb.callUid);
				if (call)
				{
					call->connected = true;
					call->timeTalkStart = Now();
					call->paiPeerUri = cb.paiPeerUri;
					call->paiPeerName = GetPeerName(cb.paiPeerName);
					call->codecName = cb.codecName;
					if (call->isStream)
					{
						call->codecName = call->streamCodec;
						break;
					}
					call->lastScode = 200;
					call->lastReplyLine = "200 OK";

					PhoneInterface::UpdateRing(0);
					if (call->tmrAutoAnswer)
					{
						call->tmrAutoAnswer->Enabled = false;
					}
					if (appSettings.uaConf.recording.enabled && call->recording == false &&
						((appSettings.uaConf.recording.recStart == UaConf::RecordingCfg::RecStartCallEarly) || (appSettings.uaConf.recording.recStart == UaConf::RecordingCfg::RecStartCallConfirmed))
						)
					{
						StartRecording(*call);
					}
					if (call->incoming == true && appSettings.HttpQuery.openMode == Settings::_HttpQuery::openAutomaticOnIncomingAnswer)
					{
						HttpQuery(call);
					}
					if (appSettings.SipAccessUrl.accessMode == Settings::_SipAccessUrl::accessModeAlwaysActiveOnConfirmed ||
						(appSettings.SipAccessUrl.accessMode == Settings::_SipAccessUrl::accessModeFromMsgOnConfirmed && call->accessUrlMode == 2)) {
						AccessCallUrl(call);
					}				
				}
				break;
			}
			case Callback::CALL_STATE_TRANSFER: {
				Call *call = Calls::FindByUid(cb.callUid);
				if (call)
				{
					call->uri = cb.caller;
					call->peerName = GetPeerName(cb.callerName);
				}
				break;
			}
			case Callback::CALL_STATE_TRANSFER_OOD:
				if (appSettings.uaConf.handleOodRefer)
				{
					Call *call = Calls::GetCurrentCall();
					if (call)
					{
						if (call->uri == "" && call->incoming == false && !call->isStream)
						{
							int TODO__EXTRACT_NUMBER_FROM_URI_IF_SERVER_IS_MATCHING;	// otherwise full URI goes into history
							AnsiString target = cb.caller;
							if (target != "")
							{
								unsigned int callUid;
								MakeCall(target, callUid);
							}
						}
					}
				}
				else
				{
					LOG("Incoming REFER: ignoring out-of-dialog transfer, see configuration\n");
				}
				break;
			case Callback::CALL_STATE_CLOSED: {
				PhoneInterface::CancelNameRequestsV2(cb.callUid);
				Call * call = Calls::FindByUid(cb.callUid);
				if (call)
				{
					if (cb.scode != 0)
					{
						call->lastScode = cb.scode;
						call->lastReplyLine = cb.caller;
					}
					if (!call->isStream)
						Calls::SetPreviousCall(*call);

					if (cb.caller != "")
					{
						call->sipReason = cb.caller;
					}
					bool completedElsewhere = (call->sipReason.UpperCase() == CALL_COMPLETED_ELSEWHERE);

					History::Entry entry = MakeHistoryEntry(*call);
					if (!call->connected && entry.incoming && !call->disconnecting && !completedElsewhere)
					{
						SetNotificationIcon(true);
					}

					if (!(appSettings.history.ignoreCallsCompletedElsewhere && completedElsewhere))
					{
						history.AddEntry(entry);
						UpdateCallHistory();
					}

					if (!call->isStream)
					{
						buttons.UpdateBtnState(Button::HOLD, false);
						buttons.UpdateBtnState(Button::MUTE, false);
					}
					if (call->tmrAutoAnswer)
					{
						call->tmrAutoAnswer->Enabled = false;
					}
					if (!call->isStream)
						frmTrayNotifier->HideWindow();
				#if 0
					lbl2ndParty->Caption = "";
					lbl2ndPartyDesc->Caption = "";
				#endif
					if (!call->isStream && call == Calls::GetCurrentCall())
					{
						PhoneInterface::UpdateCallState(0, "");
					}
					if (call->GetState() == Callback::CALL_STATE_INCOMING && Calls::CountIncoming() == 1)
					{
						// this was last ringing call
						PhoneInterface::UpdateRing(0);
					}
				}
				break;
			}
			default:
				LOG("Unhandled call state = %d\n", static_cast<int>(cb.state));
				break;
			}

			Call *call = Calls::FindByUid(cb.callUid);
			if (call)
			{
				call->SetState(cb.state);
				if (call == Calls::GetCurrentCall())
				{
					UpdateMainCallDisplay();
					if (cb.state == Callback::CALL_STATE_CLOSED)
					{
						tmrClearCallState->Enabled = true;
					}
					else
					{
						tmrClearCallState->Enabled = false;
					}
				}
			}

			if (cb.state == Callback::CALL_STATE_INCOMING)
			{
				if (appSettings.trayNotifier.showOnIncoming)
				{
					if (
						(Visible == false || appSettings.trayNotifier.skipIfMainWindowVisible == false) &&
						((answered && appSettings.trayNotifier.hideWhenAnsweringCallAutomatically) == false)
						)
					{
						if (call)
						{
							AnsiString party = GetClip(call->getPeerUri(), appSettings.Display.bUserOnlyClip);
							AnsiString desc = GetCallDisplayName(*call);
							ShowTrayNotifier(call->uid, desc, party, call->incoming);
						}
					}
				}
				if (appSettings.frmMain.bRestoreOnIncomingCall)
				{
					if (IsIconic(Application->Handle))
					{
						//Application->Restore();	// this takes focus
						ShowWindow(Application->Handle, SW_SHOWNOACTIVATE);
					}
					//SetForegroundWindow( Application->Handle );
					//this->BringToFront();
					// https://stackoverflow.com/questions/19136365/win32-setforegroundwindow-not-working-all-the-time
					SetWindowPos(this->Handle, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
					if (appSettings.frmMain.bAlwaysOnTop == false)
					{
						SetWindowPos(this->Handle, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
					}
				}
			}

			if (frmTrayNotifier && !streamEvent)
			{
            	frmTrayNotifier->SetCallState(cb.state);
			}

			PhoneInterface::UpdateCallStateV2(GetCallInfoV2(cb.callUid, cb.state));

			if (appSettings.Scripts.onCallState != "")
			{
				AnsiString asScriptFile;
				bool handled = true;
				asScriptFile.sprintf("%s\\scripts\\%s", Paths::GetProfileDir().c_str(), appSettings.Scripts.onCallState.c_str());
				RunScriptFile(SCRIPT_SRC_ON_CALL_STATE, cb.callUid, asScriptFile.c_str(), handled);
			}

			if (cb.state == Callback::CALL_STATE_CLOSED)
			{
				if (call)
					ClearLineButton(call->btnId);
				Calls::RemoveByUid(cb.callUid);
				Calls::ResumeHeldCallIfNoActive();
			}

			break;
		}
		case Callback::CALL_RTP_SUMMARY:
		{
			Call *call = Calls::FindByUid(cb.callUid);
			if (call)
			{
				call->rtpSummary = cb.rtp;
			}
			LOG("Call [uid = %u] RTP summary: %s\n", cb.callUid, cb.rtp.ToLogLine().c_str());
			break;
		}
		case Callback::CALL_REINVITE_RECEIVED:
		{
			Call *call = Calls::FindByUid(cb.callUid);
			if (call)
			{
				UpdateUriOnReinvite(call->uri, cb.caller);
				call->peerName = GetPeerName(cb.callerName);
				UpdateUriOnReinvite(call->paiPeerUri, cb.paiPeerUri);
				call->paiPeerName = GetPeerName(cb.paiPeerName);
				call->ShowOnLineButton();
				if (call == Calls::GetCurrentCall())
				{
					UpdateMainCallDisplay();

					int TODO__TRAY_NOTIFIER_MULTIPLE_CALLS;
					frmTrayNotifier->SetData(call->uid, lbl2ndPartyDesc->Caption, lbl2ndParty->Caption, false);
				}
			}
			break;
		}
		case Callback::CALL_DTMF_STATE:
		{
			if (cb.dtmfActive == true)
			{
				Call *call = Calls::FindByUid(cb.callUid);
				if (call)
				{
					call->dtmfRxQueue.push_back(cb.dtmf[1]);
				}
			}
			break;
		}
		case Callback::REG_STATE:
		{
			int accountId = (cb.accountId >= 0) ? cb.accountId : 0;
			LOG("Account #%d registration state: %s\n", accountId, Callback::GetRegStateTranslatedDescription(cb.reg_state).c_str());
			Registration &reg = registrations[accountId];
			reg.known = true;
			reg.state = cb.reg_state;
			reg.prm = cb.prm;
			UpdateRegistrationStatus();	// current account text, hint and error icon for all accounts
			UpdateAccountButtons();

			if (cb.reg_state == Callback::REG_STATE_REGISTER_OK) {
				HandleCommandLine();
			}
			PhoneInterface::UpdateRegistrationState(cb.accountId, cb.reg_state);

			if (appSettings.Scripts.onRegistrationState != "")
			{
				AnsiString asScriptFile;
				bool handled = true;
				asScriptFile.sprintf("%s\\scripts\\%s", Paths::GetProfileDir().c_str(), appSettings.Scripts.onRegistrationState.c_str());
				RunScriptFile(SCRIPT_SRC_ON_REGISTRATION_STATE, accountId, asScriptFile.c_str(), handled);
			}

			break;
		}
		case Callback::RECORDER_STATE:
		{
			Call *call = Calls::FindByUid(cb.callUid);
			if (call)
			{
				Recorder &recorder = call->recorder;
				recorder.state = cb.rec_state;

				if (appSettings.Scripts.onRecorderState != "")
				{
					AnsiString asScriptFile;
					bool handled = true;
					asScriptFile.sprintf("%s\\scripts\\%s", Paths::GetProfileDir().c_str(), appSettings.Scripts.onRecorderState.c_str());
					RunScriptFile(SCRIPT_SRC_ON_RECORDER_STATE, call->uid, asScriptFile.c_str(), handled);
				}
			}
			break;
		}
		case Callback::ENCRYPTION_STATE:
		{
			Call *call = Calls::FindByUid(cb.callUid);
			if (call)
			{
				call->zrtp.sessionId = cb.zrtp.sessionId;
				call->zrtp.active = cb.zrtp.active;
				call->zrtp.sas = cb.zrtp.sas;
				call->zrtp.cipher = cb.zrtp.cipher;
				call->zrtp.verified = cb.zrtp.verified;
				if (appSettings.Scripts.onEncryptionState != "")
				{
					AnsiString asScriptFile;
					bool handled = true;
					asScriptFile.sprintf("%s\\scripts\\%s", Paths::GetProfileDir().c_str(), appSettings.Scripts.onEncryptionState.c_str());
					RunScriptFile(SCRIPT_SRC_ON_ENCRYPTION_STATE, cb.zrtp.sessionId, asScriptFile.c_str(), handled);
				}
			}
			break;
		}
		case Callback::APP_STATE:
		{
			AnsiString text;
			this->appState = cb.app_state;
			/** \note Settings menu is disabled while initializing app */
			switch(cb.app_state)
			{
			case Callback::APP_INIT_FAILED:
				SetStatus("Failed to init application");
				SetErrorIcon(true);
				HandleCommandLine();
				appStartFailCount++;
				break;
			case Callback::APP_START_FAILED:
				SetStatus("Failed to start application");
				SetErrorIcon(true);
				HandleCommandLine();
				appStartFailCount++;
				break;
			case Callback::APP_STARTED:
				UaCustomRequests::Clear();
				SetErrorIcon(false);
				text = "Initialized";
				appStartFailCount = 0;
				if (appSettings.uaConf.accounts.size())
				{
					const UaConf::Account &acc = appSettings.uaConf.accounts[appSettings.GetCurrentAccountId()];
					if (acc.user.length())
					{
						text.cat_sprintf(": %s@%s",
							acc.user.c_str(),
							acc.reg_server.c_str());
					}
					else if (acc.reg_server.length())
					{
						text.cat_sprintf(": %s",
							acc.reg_server.c_str());
					}
					if (acc.reg_expires == 0)
					{
						SetStatus(text);
						HandleCommandLine();
					}
				}
				else
				{
					SetStatus(text);
					HandleCommandLine();					
				}
				break;
			default:
				assert(!"Unhandled app state");
				break;
			}
			break;
		}
		case Callback::DLG_INFO_STATE:
		{
			if (cb.contactId < 0 || cb.contactId >= (int)appSettings.uaConf.contacts.size())
				break;
			enum dialog_info_direction direction = DIALOG_INFO_DIR_UNKNOWN;
			AnsiString remoteIdentity;
			AnsiString remoteIdentityDisplay;
			bool updateRemoteIdentity = true;
			enum dialog_info_status dlgInfoState = DIALOG_INFO_UNKNOWN;

			UaConf::Contact &contact = appSettings.uaConf.contacts[cb.contactId];

			struct dialog_data *ddata = NULL;
			for (unsigned int i=0; i<cb.ddata_cnt; i++)
			{
				struct dialog_data *d = &cb.ddata[i];
				if (appSettings.frmMain.dialogInfoPreferredState == Settings::_frmMain::DIALOG_INFO_PREFERRED_FIRST)
				{
					ddata = d;
					break;
				}
				else if (appSettings.frmMain.dialogInfoPreferredState == Settings::_frmMain::DIALOG_INFO_PREFERRED_EARLY)
				{
					if (d->status == DIALOG_INFO_EARLY)
					{
						ddata = d;
						break;
					}
				}
				else if (appSettings.frmMain.dialogInfoPreferredState == Settings::_frmMain::DIALOG_INFO_PREFERRED_CONFIRMED)
				{
					if (d->status == DIALOG_INFO_CONFIRMED)
					{
						ddata = d;
						break;
					}
				}
			}
			if (ddata == NULL)
			{
				for (unsigned int i=0; i<cb.ddata_cnt; i++)
				{
					struct dialog_data *d = &cb.ddata[i];
					if (d->status == DIALOG_INFO_EARLY || d->status == DIALOG_INFO_CONFIRMED)
					{
						ddata = d;
						break;
					}
				}
			}
			if (ddata == NULL)
			{
				if (cb.ddata_cnt > 0)
					ddata = &cb.ddata[0];
			}
			if (ddata)
			{
				dlgInfoState = ddata->status;
				if (!appSettings.frmMain.bSpeedDialIgnoreDialogInfoRemoteIdentity)
				{

					if (dlgInfoState == DIALOG_INFO_TERMINATED && appSettings.frmMain.bSpeedDialIgnoreOrClearDialogInfoRemoteIdentityIfTerminated)
					{
						// clearing/ignoring remote identity if call is terminated
					}
					else
					{
						direction = ddata->direction;
						remoteIdentity = ddata->identity;
						remoteIdentityDisplay = GetPeerName(ddata->identity_display);
						if (!remoteIdentity.Length() && !remoteIdentityDisplay.Length() && appSettings.frmMain.bSpeedDialKeepPreviousDialogInfoRemoteIdentityIfMissing)
						{
							updateRemoteIdentity = false;
						}
					}
				}
				if (updateRemoteIdentity)
				{
					contact.direction = direction;
					contact.remoteIdentity = remoteIdentity.c_str();
					contact.remoteIdentityDisplay = remoteIdentityDisplay.c_str();
				}
			}
			contact.dialog_info_state = dlgInfoState;
			std::list<int> &ids = appSettings.uaConf.contacts[cb.contactId].btnIds;
			std::list<int>::iterator iter;
			for (iter = ids.begin(); iter != ids.end(); ++iter)
			{
				buttons.UpdateDlgInfoState(*iter, dlgInfoState, updateRemoteIdentity, direction, remoteIdentity, remoteIdentityDisplay);
			}

			if (appSettings.Scripts.onDialogInfo != "")
			{
				AnsiString asScriptFile;
				bool handled = true;
				asScriptFile.sprintf("%s\\scripts\\%s", Paths::GetProfileDir().c_str(), appSettings.Scripts.onDialogInfo.c_str());
				RunScriptFile(SCRIPT_SRC_ON_DIALOG_INFO, cb.contactId, asScriptFile.c_str(), handled);
			}
			break;
		}
		case Callback::PRESENCE_STATE:
		{
			if (cb.contactId < 0 || cb.contactId >= (int)appSettings.uaConf.contacts.size())
				break;
			AnsiString note = cb.presenceNote;
			if (appSettings.frmMain.bSpeedDialIgnorePresenceNote)
			{
				note = "";
			}
			std::list<int> &ids = appSettings.uaConf.contacts[cb.contactId].btnIds;
			std::list<int>::iterator iter;
			for (iter = ids.begin(); iter != ids.end(); ++iter)
			{
				buttons.UpdatePresenceState(*iter, cb.presenceState, note);
			}
			break;
		}
		case Callback::MWI_STATE:
		{
			int accountId = (cb.accountId >= 0) ? cb.accountId : 0;
			SetNotificationIcon(cb.mwiNewMsg > 0);
			buttons.UpdateMwiState(accountId, cb.mwiNewMsg, cb.mwiOldMsg);
			PhoneInterface::UpdateMwi(accountId, cb.mwiNewMsg, cb.mwiOldMsg);
			break;
		}
		case Callback::PAGING_TX_STATE:
		{
			// per-stream state is handled as call state (CALL_STATE_ESTABLISHED / CLOSED, Call::isStream);
			// here: summary state - any stream active
			bool active = false;
			{
				std::vector<Calls::CallInfo> info = Calls::GetCallsInfo();
				for (unsigned int i=0; i<info.size(); i++)
				{
					if (info[i].isStream && info[i].state == Callback::CALL_STATE_ESTABLISHED)
						active = true;
				}
			}
			if (active == pagingTx.active)
				break;
			pagingTx.active = active;
			pagingTx.state = active ? Callback::PAGING_TX_STARTED : Callback::PAGING_TX_ENDED;
			PhoneInterface::UpdatePagingTxState(active ? 1 : 0);

			if (appSettings.Scripts.onStreamingState != "")
			{
				AnsiString asScriptFile;
				bool handled = true;
				asScriptFile.sprintf("%s\\scripts\\%s", Paths::GetProfileDir().c_str(), appSettings.Scripts.onStreamingState.c_str());
				RunScriptFile(SCRIPT_SRC_ON_STREAMING_STATE, -1, asScriptFile.c_str(), handled);
			}

			break;
		}
		case Callback::EVENT_TALK:
		{
			if (Calls::CountCalls() == 1 || appSettings.Calls.enableAutoAnswerEvenIfAnotherCallIsActive)
			{
				Call *call = Calls::GetCurrentCall();
				if (call && call->incoming)
				{
					if (appSettings.uaConf.answerOnEventTalk)
					{
						Answer(call->uid);
					}
					else
					{
						LOG("Ignoring \"Event: talk\" (enable in configuration)\n");
					}
				}
			}
			break;
		}
		case Callback::AUDIO_ERROR:
		{
			Call *call = Calls::FindByUid(cb.callUid);
			if (call)
			{
				bool handled = false;
				call->audioErrorCount++;
				if (appSettings.Scripts.onAudioDeviceError != "")
				{
					AnsiString asScriptFile;
					asScriptFile.sprintf("%s\\scripts\\%s", Paths::GetProfileDir().c_str(), appSettings.Scripts.onAudioDeviceError.c_str());
					RunScriptFile(SCRIPT_SRC_ON_AUDIO_ERROR, cb.callUid, asScriptFile.c_str(), handled);
				}
				PhoneInterface::UpdateAudioError();
				bool endOfFile = (cb.audioErrorCode == 0);
				LOG("Call %u: audio %s (%d, %s)\n", call->uid, endOfFile ? "end of file" : "error",
					cb.audioErrorCode, cb.prm.c_str());
				bool disconnect = endOfFile ?
					(appSettings.Calls.bDisconnectCallOnAudioFileEnd && !call->keepCallAtAudioFileEnd) :
					appSettings.Calls.bDisconnectCallOnAudioError;
				if (disconnect && !handled)
				{
					LOG("Disconnecting call %u on audio %s\n", call->uid, endOfFile ? "end of file" : "error");
					Hangup(call->uid);
				}
			}
			break;
		}
		case Callback::CUSTOM_REQUEST_STATUS:
		{
			if (UaCustomRequests::NotifyReply(cb.requestUid, cb.requestError, cb.scode, cb.requestReplyText) == 0)
			{
				if (appSettings.Scripts.onCustomRequestReply != "")
				{
					AnsiString asScriptFile;
					bool handled = true;
					asScriptFile.sprintf("%s\\scripts\\%s", Paths::GetProfileDir().c_str(), appSettings.Scripts.onCustomRequestReply.c_str());
					RunScriptFile(SCRIPT_SRC_ON_CUSTOM_REQUEST_REPLY, cb.requestUid, asScriptFile.c_str(), handled);
				}
			}
			break;
		}
		case Callback::SIMPLE_MESSAGE:
		{
			if (appSettings.uaConf.messages.enabled)
			{
				SIMPLE_Messages::OnIncomingMessage(cb.caller, cb.contentType, cb.body, cb.accountId);
			}
			else
			{
            	LOG("Ignoring incoming SIP SIMPLE MESSAGE - messaging is not enabled\n");
			}
			break;
		}
		case Callback::SIMPLE_MESSAGE_STATUS:
		{
			if (appSettings.uaConf.messages.enabled)
			{
				SIMPLE_Messages::OnMessageStatus(cb.requestUid, cb.requestError, cb.scode, cb.reason);
			}
			break;
		}
		default:
		{
			assert(!"Unhandled callback type");
		}
	}
}

void TfrmMain::Dial(char digit)
{
	Call *call = Calls::GetCurrentCall();

	// RTP stream: no DTMF, digits go to number edit (a call can be made during streaming)
	if (call && !call->isStream && (call->connected || call->progress))
	{
		UA->SendDigit(call->uid, digit);
	}
	else
	{
		if (digit == 'R')
		{
			return;
		}
		cbCallURI->Text = cbCallURI->Text + digit;
		// move cursor to the end
		cbCallURI->SelStart = cbCallURI->Text.Length();
		PhoneInterface::UpdateCallState(1, cbCallURI->Text.c_str());
	}
}

void TfrmMain::DialString(const std::string& digits, bool runScript)
{
	for (int i=0; i<digits.length(); i++)
	{
		const char* allowed = "0123456789ABCD*#R";
		char digit = toupper(digits[i]);
		if (strchr(allowed, digit))
		{
			Dial(digit);
			if (runScript && appSettings.Scripts.onDial != "")
			{
				AnsiString asScriptFile;
				bool handled = true;
				asScriptFile.sprintf("%s\\scripts\\%s", Paths::GetProfileDir().c_str(), appSettings.Scripts.onDial.c_str());
                int TODO__ON_DIAL_PASS_CALL_UID_TO_SCRIPT__OR_GET_CURRENT_CALL;
				RunScriptFile(SCRIPT_SRC_ON_DIAL, digit, asScriptFile.c_str(), handled);
			}
		}
	}
}

void TfrmMain::StartRecording(Call &call)
{
	if (call.isStream)
		return;
	if (appSettings.uaConf.recording.enabled == false)
	{
        LOG("Call recording is not enabled in configuration!\n");
		return;
	}

	try
	{
		AnsiString file = RecordingFile::MakeBaseName(call.incoming, call.getPeerUri().c_str(), call.uri);
		if (file != "")
		{
			if (appSettings.uaConf.recording.fileFormat == 0)
			{
				file += ".wav";
			}
			else
			{
				file += ".ogg";
			}
			if (call.recording == false)
			{
				LOG("Record file: %s\n", file.c_str());
			}
			UA->Record(call.uid, file, appSettings.uaConf.recording.channels, appSettings.uaConf.recording.side,
				appSettings.uaConf.recording.fileFormat, appSettings.uaConf.recording.bitrate,
				appSettings.uaConf.recording.opusForceStereo);
			call.recordFile = file;
			call.recording = true;
#ifdef USE_VIDEO
			if (appSettings.uaConf.recording.videoRawRemote)
			{
				// received video, same base name as the audio file (without .wav / .ogg)
				int format = VideoRawDump::EffectiveFormat(appSettings.uaConf.recording.videoFormat);
				AnsiString videoFile = file.SubString(1, file.Length() - 4) + (format == VRD_MP4 ? ".mp4" : ".h264");
				UA->VideoRawDumpStart(call.uid, videoFile, format);
			}
#endif
		}
		else
		{
			LOG("Failed to create directory for call recording!\n");
		}
	}
	catch(...)
	{}
}

void __fastcall TfrmMain::FormClose(TObject *Sender, TCloseAction &Action)
{
	if (appSettings.frmMain.bXBtnMinimize == false)
	{
        Finalize();
		Ua::Instance().Quit();
		Application->Terminate();			
		return;
	}
	if(!Application->Terminated)
	{
		if (trIcon)
		{
			ShowWindow(Application->Handle, SW_HIDE);
			Visible = false;
		}
		Action = caNone;
    }
	else
	{
		PostQuitMessage(0);
	}
}
//---------------------------------------------------------------------------


void TfrmMain::Redial(void)
{
	const std::deque<History::Entry>& entries = history.GetEntries();
	for (unsigned int i=0; i<entries.size(); i++)
	{
		const History::Entry &entry = entries[i];
		if (entry.incoming == false && entry.stream == false)
		{
			unsigned int callId;
			MakeCallOnAccount(entry.uri.c_str(), callId, entry.accountId);
			break;
		}
	}
}

void TfrmMain::HttpQuery(const Call *call)
{
	AnsiString target;
	AnsiString sipName;
	if (call && call->uri != "" && call->incoming)
	{
		target = ExtractNumberFromUri(call->uri);
		if (target == "")
		{
			target = CleanUri(call->uri);
		}
		sipName = call->getPeerName();
	}
	else
	{
		const std::deque<History::Entry>& entries = history.GetEntries();
		for (unsigned int i=0; i<entries.size(); i++)
		{
			const History::Entry &entry = entries[i];
			if (entry.incoming == true)
			{
				target = entry.uri.c_str();
				sipName = entry.peerName;
				break;
			}
		}
	}
	if (target != "")
	{
		OnHttpQuery(target, sipName);
	}
	else
	{
		LOG("HTTP query: no incoming call with number found\n");
	}
}

void TfrmMain::AccessCallUrl(const Call *call)
{
	if (call == NULL || call->accessUrl == "")
		return;
	ShellExecute(NULL, "open", call->accessUrl.c_str(), NULL, NULL, SW_SHOWNORMAL);
}

static AnsiString HttpQueryUrlEncode(const AnsiString &text)
{
	char buf[1024];
	return urlencode(buf, sizeof(buf), text.c_str());
}

void TfrmMain::OnHttpQuery(AnsiString target, AnsiString sipName)
{
	// same as displayed in main window: phonebook name if available, otherwise SIP display name
	AnsiString phonebookName;
	Contacts::Entry *entry = contacts.GetEntry(CleanUri(target));
	if (entry)
	{
		phonebookName = entry->description;
	}
	// names are passed as UTF-8 (expected in URLs); phonebook names are ANSI,
	// SIP display name is ANSI only if decoded from UTF-8 for display
	AnsiString sipNameUtf8 = appSettings.Display.bDecodeUtfDisplayToAnsi ? ::AnsiToUtf8(sipName) : sipName;
	AnsiString phonebookNameUtf8 = ::AnsiToUtf8(phonebookName);
	AnsiString nameUtf8 = (entry != NULL) ? phonebookNameUtf8 : sipNameUtf8;

	const TReplaceFlags flags = TReplaceFlags() << rfReplaceAll;
	AnsiString url = appSettings.HttpQuery.url;
	url = StringReplace(url, "[number]", HttpQueryUrlEncode(target), flags);
	url = StringReplace(url, "[name]", HttpQueryUrlEncode(nameUtf8), flags);
	url = StringReplace(url, "[sip_name]", HttpQueryUrlEncode(sipNameUtf8), flags);
	url = StringReplace(url, "[phonebook_name]", HttpQueryUrlEncode(phonebookNameUtf8), flags);
	ShellExecute(NULL, "open", url.c_str(), NULL, NULL, SW_SHOWNORMAL);
}

AnsiString TfrmMain::GetCallDisplayName(const Call &call)
{
	enum { PHONEBOOK_PRIORITY = 100 };
	Contacts::Entry *entry = contacts.GetEntry(CleanUri(call.getPeerUri()));
	if (entry && entry->description != "")
	{
		if (call.resolvedName != "" && call.resolvedNamePriority > PHONEBOOK_PRIORITY)
			return call.resolvedName;
		return entry->description;
	}
	return call.getPeerNameOrResolved();
}

void TfrmMain::ResolveCallName(const Call &call)
{
	AnsiString uri = call.getPeerUri();
	AnsiString number = ExtractNumberFromUri(uri);
	if (number == "")
		number = CleanUri(uri);
	PhoneInterface::ResolveCallNameV2(call.uid, call.incoming, number, uri, call.getPeerName());
}

void TfrmMain::OnPluginResolvedName(unsigned int callUid, AnsiString name, int priority, AnsiString source)
{
	Call *call = Calls::FindByUid(callUid);
	if (call == NULL)
		return;
	if (call->resolvedName != "" && priority < call->resolvedNamePriority)
	{
		LOG("Call %u: name \"%s\" from %s ignored (lower priority than name from %s)\n",
			callUid, name.c_str(), source.c_str(), call->resolvedNameSource.c_str());
		return;
	}
	LOG("Call %u: name resolved by %s: %s\n", callUid, source.c_str(), name.c_str());
	call->resolvedName = name;
	call->resolvedNamePriority = priority;
	call->resolvedNameSource = source;
	call->ShowOnLineButton();
	if (call == Calls::GetCurrentCall())
	{
		UpdateMainCallDisplay();
	}
	if (frmTrayNotifier && frmTrayNotifier->GetCallUid() == callUid && frmTrayNotifier->Visible)
	{
		frmTrayNotifier->SetData(call->uid, GetCallDisplayName(*call),
			GetClip(call->getPeerUri(), appSettings.Display.bUserOnlyClip), call->incoming);
	}
}

void TfrmMain::OnPluginGetCalls(PhoneInterface::CallInfoV2List &calls)
{
	const std::vector<Calls::CallInfo> info = Calls::GetCallsInfo();
	for (unsigned int i=0; i<info.size(); i++)
	{
		calls.push_back(GetCallInfoV2(info[i].uid, info[i].state));
	}
}

int TfrmMain::OnPluginMakeCall(AnsiString target, AnsiString extraHeaderLines, unsigned int &callUid, int accountId)
{
	if (MakeCallEx(target, extraHeaderLines, callUid, accountId) != 0)
		return TSIP_ERR_GENERIC;
	return TSIP_OK;
}

int TfrmMain::OnPluginAnswer(unsigned int callUid)
{
	if (!PluginV2Methods::ResolveCallUid(callUid))
		return TSIP_ERR_NOT_AVAILABLE;
	Answer(callUid);
	return TSIP_OK;
}

int TfrmMain::OnPluginHangup(unsigned int callUid, int sipCode, AnsiString reason)
{
	if (!PluginV2Methods::ResolveCallUid(callUid))
		return TSIP_ERR_NOT_AVAILABLE;
	Hangup(callUid, sipCode, reason);
	return TSIP_OK;
}


void TfrmMain::ExecuteApp(AnsiString cmd, AnsiString params)
{
	Call *call = Calls::GetCurrentCall();

	AnsiString target;
	if (call && !call->isStream && call->uri != "")
	{
		target = call->uri;
	}
	else
	{
		const std::deque<History::Entry>& entries = history.GetEntries();
		for (unsigned int i=0; i<entries.size(); i++)
		{
			const History::Entry &entry = entries[i];
			if (entry.stream)
				continue;
			target = entry.uri.c_str();
			break;
		}
	}
	if (params.Pos("[number]"))
	{
		if (target != "")
		{
			params = StringReplace(params, "[number]", target, TReplaceFlags() << rfReplaceAll);
		}
		else
		{
			return;
		}
	}
	ShellExecute(NULL, "open", cmd.c_str(), params.c_str(), NULL, SW_SHOWNORMAL);
}

void TfrmMain::OnPhonebookEdit(AnsiString uri)
{
	bool adding = false;
	// the editor works on a copy: the contacts file can be reloaded while it is open (file changed,
	// polled by a timer) and that frees the entries of the list
	Contacts::Entry original;
	Contacts::Entry edited;
	const Contacts::Entry *found = contacts.GetEntry(uri);
	if (found == NULL)
	{
		adding = true;
		edited.uri1 = uri;
	}
	else
	{
		original = *found;
		edited = *found;
	}
	frmContactEditor->Start(&edited, appSettings.Contacts.storeNoteInSeparateFile);
	if (frmContactEditor->isConfirmed())
	{
		if (!adding)
		{
			Contacts::Entry *current = contacts.FindSame(original);
			if (current)
				*current = edited;
			else
				adding = true;		// removed meanwhile: not lost
		}
		if (adding)
		{
			contacts.GetEntries().push_back(edited);
		}
		contacts.Sort();
		contacts.Update();
		contacts.Write();
		history.RefreshContactNames();
	}
}

AnsiString TfrmMain::OnGetContactName(AnsiString uri)
{
	Contacts::Entry *entry = contacts.GetEntry(CleanUri(uri));
	if (entry)
	{
        return entry->description;
	}
	return "";
}

void TfrmMain::OnProgrammableBtnClick(int id, TProgrammableButton* btn)
{
	assert(id >= 0 && id < buttons.btnConf.size());
	ButtonConf &cfg = buttons.btnConf[id];
	if (cfg.inactive)
	{
		return;
	}

	if (appSettings.Scripts.onProgrammableButton != "")
	{
		AnsiString asScriptFile;
		bool handled = false;
		asScriptFile.sprintf("%s\\scripts\\%s", Paths::GetProfileDir().c_str(), appSettings.Scripts.onProgrammableButton.c_str());
		RunScriptFile(SCRIPT_SRC_BUTTON, id, asScriptFile.c_str(), handled);
		if (handled)
		{
			return;
		}
	}

	bool down = btn->GetDown();
	switch (cfg.type)
	{
	case Button::DISABLED:
		LOG("Button with id = %d is disabled\n", id);	
		break;
	case Button::MWI: {
		unsigned int callUid;
		MakeCallOnAccount(cfg.number.c_str(), callUid, cfg.GetAccountId());
		break;
	}
	case Button::BLF:
	case Button::PRESENCE:
	case Button::SPEED_DIAL: {
		std::string dial = cfg.number;
		// BLF / presence: account used for subscription; speed dial: optional account (-1: phonebook / current account)
		int btnAccountId = (cfg.type == Button::SPEED_DIAL) ? cfg.accountId : cfg.GetAccountId();
		if (cfg.type == Button::BLF) {
			// possible override of default number depending on state
			// (allows definining pickup number like with Yealink phones and more)
			enum dialog_info_status status = btn->GetState();
			switch (status) {
			case DIALOG_INFO_UNKNOWN:
				if (cfg.blfOverrideIdle.active)
					dial = cfg.blfOverrideIdle.number;
				break;
			case DIALOG_INFO_TERMINATED:
				if (cfg.blfOverrideTerminated.active)
					dial = cfg.blfOverrideTerminated.number;
				break;
			case DIALOG_INFO_EARLY:
				if (cfg.blfOverrideEarly.active)
					dial = cfg.blfOverrideEarly.number;
				break;
			case DIALOG_INFO_CONFIRMED:
				if (cfg.blfOverrideConfirmed.active)
					dial = cfg.blfOverrideConfirmed.number;
				break;
			}
		}
		Call *call = Calls::GetCurrentCall();
		if (call && call->connected && !call->isStream)	// RTP stream: make a call as when idle
		{
			switch (cfg.blfActionDuringCall)
			{
			case ButtonConf::BLF_IN_CALL_NONE:
				break;
			case ButtonConf::BLF_IN_CALL_DTMF:
				// add prefix (optional in configuration)
				dial = cfg.blfDtmfPrefixDuringCall + dial;
				DialString(dial, false);
				break;
			case ButtonConf::BLF_IN_CALL_TRANSFER:
				UA->Transfer(call->uid, dial.c_str());
				break;
			case ButtonConf::BLF_IN_CALL_MAKE_ANOTHER_CALL:
				{
					unsigned int callUid;
					if (MakeCallOnAccount(dial.c_str(), callUid, btnAccountId) == 0)
					{
						Calls::SetCurrentCallUid(callUid);
					}
				}
				break;
			case ButtonConf::BLF_IN_CALL_TRANSFER_OR_MAKE_ANOTHER_CALL:
				if ((GetAsyncKeyState(VK_CONTROL) & 0x8000) == 0)
				{
					// Ctrl not pressed => blind transfer
					UA->Transfer(call->uid, dial.c_str());
				}
				else
				{
					// Ctrl pressed => making new call, possibly for attended transfer
					unsigned int callUid;
					if (MakeCallOnAccount(dial.c_str(), callUid, btnAccountId) == 0)
					{
						Calls::SetCurrentCallUid(callUid);
					}
				}
				break;
			default:
				assert(0);
				break;
			}
		}
		else
		{
			unsigned int callUid;
			MakeCallOnAccount(dial.c_str(), callUid, btnAccountId);
		}
		break;
	}
	case Button::REDIAL:
		Redial();
		break;
	case Button::DTMF: {
		DialString(cfg.number, true);
		break;
	}
	case Button::TRANSFER: {
		AnsiString target = cfg.number.c_str();
		if (target == "")
		{
			if (edTransfer->Text == asTransferHint || edTransfer->Text == "")
				return;
			target = edTransfer->Text;
		}
		Call *call = Calls::GetCurrentCall();
		if (call)
		{
			UA->Transfer(call->uid, target);
		}
		break;
	}
	case Button::ATTENDED_TRANSFER: {
		Call *call = Calls::GetCurrentCall();
		int TODO__IS_CHECKING_STATE_REALLY_NEEDED;
		if (call)
		{
			if (call->GetState() == Callback::CALL_STATE_ESTABLISHED)
			{
				int TODO__ATT_TRANSFER_FOR_MORE_THAN_2_CALLS;
				if (Calls::CountCalls() == 2)
				{
					std::vector<unsigned int> ids = Calls::GetUids();
					for (unsigned int i=0; i<ids.size(); i++)
					{
						if (ids[i] == call->uid)
							continue;
						Call *secondCall = Calls::FindByUid(ids[i]);
						if (secondCall && !secondCall->isStream && secondCall->GetState() == Callback::CALL_STATE_ESTABLISHED)
						{
							UA->TransferReplace(call->uid, secondCall->uid);
							break;
						}
						else
						{
							LOG("Attended transfer: no second call or second call not established!\n");
						}
					}
				}
				else
				{
                	LOG("Attended transfer requires 2 simultaneous calls\n");
				}
			}
			else
			{
				LOG("Attended transfer: current call is not established!\n");
			}
		}
		else
		{
			LOG("Attended transfer: no current call!\n");
		}
		break;
	}
	case Button::HOLD: {
		Call *call = Calls::GetCurrentCall();
		if (call) {
			call->setHold(down);
		}
		break;
	}
	case Button::CONFERENCE_START: {
		// unhold all calls first
		Calls::SetHold(false);
		UA->ConferenceStart();
		break;
	}
	case Button::REREGISTER:
		UA->ReRegister(-1);
		break;
	case Button::UNREGISTER:
		UA->UnRegister(-1);
		break;
	case Button::MUTE: {
		Call *call = Calls::GetCurrentCall();
		if (call) {
			call->setMute(down);
		}
		break;
	}
	case Button::MUTE_RING:
		buttons.UpdateBtnState(cfg.type, down);
		muteRing = down;
		if (muteRing)
		{
			bool mutePlugins = false;
			const std::vector<Calls::CallInfo> calls = Calls::GetCallsInfo();
			for (unsigned int i=0; i<calls.size(); i++)
			{
				if (calls[i].incoming)
				{
					UA->PlayStop(calls[i].uid);
					mutePlugins = true;
				}
			}
			if (mutePlugins)
			{
				int TODO__PHONE_INTERFACE_CALL_ID;
				PhoneInterface::UpdateRing(0);
			}
		}
		break;
	case Button::CONTACT_NOTE:
		if (lastContactEntry && !(appSettings.Contacts.storeNoteInSeparateFile && lastContactEntry->file == ""))
		{
			ShowContactPopup(lastContactEntry);
		}
		else
		{
			Call *call = Calls::GetCurrentCall();
			if (call)
			{
				AnsiString num = call->getPeerUri();
				if (num != "")
				{
					OnPhonebookEdit(num);
				}
			}
		}
		break;
	case Button::CONTACT_FILE:
		if (lastContactEntry)
		{
			OpenContactFile(lastContactEntry);
		}
		break;
	case Button::HTTP_QUERY: {
		Call *call = Calls::GetCurrentCall();
		/** \note HttpQuery accepts also NULL, taking number from last history entry in this case */
		HttpQuery(call);
		break;
	}
	case Button::EXECUTE:
		ExecuteApp(cfg.number.c_str(), cfg.arg1.c_str());
		break;
	case Button::PAGING_TX: {
		unsigned int callUid;
		StartStream(cfg.number.c_str(), cfg.pagingTxWaveFile.c_str(), cfg.pagingTxCodec.c_str(), cfg.pagingTxPtime, callUid);
		break;
	}
	case Button::SCRIPT: {
		if (cfg.script == "")
		{
			AnsiString msg;
			msg.sprintf("Script file is not configured for button #%d.", id);
			MessageBox(this->Handle, msg.c_str(), this->Caption.c_str(), MB_ICONEXCLAMATION);
			break;
		}
		AnsiString asScriptFile;
		bool handled = true;
		asScriptFile.sprintf("%s\\scripts\\%s", Paths::GetProfileDir().c_str(), cfg.script.c_str());
		RunScriptFile(SCRIPT_SRC_BUTTON, id, asScriptFile.c_str(), handled);
		break;
	}
	case Button::SIP_ACCESS_URL: {
		Call *call = Calls::GetCurrentCall();
		if (call)
		{
			AccessCallUrl(call);
		}
		break;
	}
	case Button::SWITCH_AUDIO_SOURCE: {
		Call *call = Calls::GetCurrentCall();
		if (call)
		{
			UA->SwitchAudioSource(call->uid, cfg.audioRxMod.c_str(), cfg.audioRxDev.c_str());
		}
		break;
	}
	case Button::SWITCH_AUDIO_PLAYER: {
		Call *call = Calls::GetCurrentCall();
		if (call)
		{
			UA->SwitchAudioPlayer(call->uid, cfg.audioTxMod.c_str(), cfg.audioTxDev.c_str());
		}
		break;
	}
	case Button::SWITCH_VIDEO_SOURCE: {
		Call *call = Calls::GetCurrentCall();
		if (call)
		{
			UA->SwitchVideoSource(call->uid, cfg.videoRxMod.c_str(), cfg.videoRxDev.c_str());
		}
		break;
	}
	case Button::HANGUP: {
		Call *call = Calls::GetCurrentCall();
		if (call)
		{
			Hangup(call->uid, cfg.sipCode, cfg.sipReason.c_str());
		}
		break;
	}
	case Button::HANGUP_ALL: {
		std::vector<unsigned int> uids = Calls::GetUids();
		for (unsigned int i=0; i<uids.size(); i++)
		{
			Hangup(uids[i], cfg.sipCode, cfg.sipReason.c_str());
		}
		break;
	}
	case Button::CALL_MAKE_OR_ANSWER: {
		btnMakeCallClick(NULL);
		break;
	}
	case Button::CALL_ANSWER: {
		Call* call = Calls::GetCurrentCall();
		if (call && call->incoming)
		{
			Answer(call->uid);
		}
		break;
	}
	case Button::RESUBSCRIBE:
		UA->Resubscribe();
		break;
	case Button::ACCOUNT:
		SetCurrentAccount(cfg.GetAccountId());
		break;
	case Button::SEND_TEXT_MESSAGE: {
		AnsiString target = cfg.number.c_str();
		if (target == "")
		{
			target = cbCallURI->Text;
		}
		SIMPLE_Messages::Send(target, "", false);
		break;
	}
	case Button::RECORD: {
		Call *call = Calls::GetCurrentCall();
		if (call)
		{
			StartRecording(*call);
		}
		break;
	}
	case Button::RECORD_PAUSE: {
		Call *call = Calls::GetCurrentCall();
		if (call)
		{
			if (call->recording)
			{
				LOG("Pause recording\n");
				UA->RecordPause(call->uid);
			}
			else
			{
				LOG("RECORD_PAUSE: not recording\n");
			}
		}
		break;
	}
	case Button::SHOW_SETTINGS:
		if (appSettings.frmMain.bHideSettings == false)
		{
			actShowSettingsExecute(NULL);
        }
		break;
	case Button::MINIMIZE:
		Application->Minimize();
		break;
	case Button::SHOW_LOG:
		actShowLogExecute(NULL);
		break;
	case Button::EXIT:
		actExitExecute(NULL);	
		break;
	case Button::UA_RESTART:
		SetStatus("Restarting UA (manual restart)...");
		Ua::Instance().Restart();
		break;
	case Button::AUTO_ANSWER_DND:
		if (cfg.accountId >= 0 && cfg.accountId < (int)appSettings.uaConf.accounts.size())
		{
			// per-account auto answer / DND
			UaConf::Account &acc = appSettings.uaConf.accounts[cfg.accountId];
			if (down)
			{
				acc.autoAnswer = false;
			}
			else
			{
				acc.autoAnswer = true;
				acc.autoAnswerCode = cfg.sipCode;
				acc.autoAnswerReason = cfg.sipReason;
			}
		}
		else if (down)
		{
			appSettings.uaConf.autoAnswer = false;
		}
		else
		{
			appSettings.uaConf.autoAnswer = true;
			appSettings.uaConf.autoAnswerCode = cfg.sipCode;
			appSettings.uaConf.autoAnswerReason = cfg.sipReason;
		}
		UpdateAutoAnswer();
		if (appSettings.Write(Paths::GetConfig()) != 0)
		{
			LOG("Failed to write main configuration\n");
		}
		break;
	case Button::ZRTP_VERIFY_SAS:
		UA->ZrtpVerifySas(Calls::GetCurrentCallUid(), true);
		break;
	case Button::ZRTP_UNVERIFY_SAS:
		UA->ZrtpVerifySas(Calls::GetCurrentCallUid(), false);
		break;
	case Button::LINE: {
		tmrClearCallState->Enabled = false;
		unsigned int prevUid = Calls::GetCurrentCallUid();
		Calls::OnLineButtonClick(id, btn);
		if (prevUid != Calls::GetCurrentCallUid())
		{
			UpdateMainCallDisplay();
		}
		break;
	}

	default:
		LOG("Unhandled BTN type = %d\n", static_cast<int>(cfg.type));
		break;
	}
}

void TfrmMain::OnProgrammableBtnMouseUpDown(int id, TProgrammableButton* btn)
{
	assert(id >= 0 && id < buttons.btnConf.size());

	if (appSettings.Scripts.onProgrammableButtonMouseUpDown != "")
	{
		AnsiString asScriptFile;
		bool handled = false;
		asScriptFile.sprintf("%s\\scripts\\%s", Paths::GetProfileDir().c_str(), appSettings.Scripts.onProgrammableButtonMouseUpDown.c_str());
		RunScriptFile(SCRIPT_SRC_BUTTON_MOUSE_UP_DOWN, id, asScriptFile.c_str(), handled);
	}
}

void TfrmMain::OnRestartUa(void)
{
	if (!appSettings.uaConf.sip.disableUserAgent)
	{
		buttons.UpdateContacts(appSettings.uaConf.contacts);
		Ua::Instance().Restart();
	}
}

void TfrmMain::RunScriptFile(int srcType, int srcId, AnsiString filename, bool &handled, bool showLog)
{
	ScriptContext context(static_cast<enum ScriptSource>(srcType), srcId);
	RunScriptFile2(context, filename, handled, showLog);
}

void TfrmMain::RunScriptFile2(const ScriptContext &context, AnsiString filename, bool &handled, bool showLog)
{
	if (showLog)
	{
    	LOG("Running Lua script: %s\n", ExtractFileName(filename).c_str());
	}
	std::auto_ptr<TStrings> strings(new TStringList());
	if (FileExists(filename))
	{
		AnsiString scriptText;
		try
		{
			strings->LoadFromFile(filename);
			scriptText = strings->Text;
		}
		catch(...)
		{
			AnsiString msg;
			msg.sprintf("Failed to load script file (%s).", filename.c_str());
			MessageBox(this->Handle, msg.c_str(), this->Caption.c_str(), MB_ICONEXCLAMATION);
			return;
		}
		bool breakReq = false;
		RunScript2(context, scriptText, breakReq, handled);
	}
	else
	{
		AnsiString msg;
		msg.sprintf("Script file not found (%s).", filename.c_str());
		MessageBox(this->Handle, msg.c_str(), this->Caption.c_str(), MB_ICONEXCLAMATION);
	}
}

int TfrmMain::RunScript(int srcType, int srcId, AnsiString script, bool &breakRequest, bool &handled)
{
	ScriptContext context(static_cast<enum ScriptSource>(srcType), srcId);
	return RunScript2(context, script, breakRequest, handled);
}

int TfrmMain::RunScript2(const ScriptContext &context, AnsiString script, bool &breakRequest, bool &handled)
{
	ScriptExec scriptExec(
		context, breakRequest, handled,
		&MakeCall, &Hangup, &Answer, &Redial, &OnGetDial, &OnSetDial,
		&DialString,
		&OnGetContactName,
		&OnGetStreamingState,
		&OnSetTrayIcon,
		&OnGetRegistrationState,
		&OnPluginSendMessageText, &OnPluginEnable,
		&OnRecordStart,
		&ShowTrayNotifier,
		&HideTrayNotifier,
		&UpdateSettingsFromJson,
		&UpdateButtonsFromJson, &UpdateButtonFromJson,
		&MainMenuShow,
		&ApplicationShow,
		&ApplicationHide,
		&ApplicationClose
		);
	scriptExec.Run(script.c_str());
	return 0;
}

void __fastcall TfrmMain::edTransferEnter(TObject *Sender)
{
	if (edTransfer->Text == asTransferHint)
	{
		edTransfer->Text = "";
	}
}
//---------------------------------------------------------------------------


void __fastcall TfrmMain::btnSpeedDialPanelClick(TObject *Sender)
{
	ToggleSpeedDial();
}
//---------------------------------------------------------------------------

void TfrmMain::UpdateLogConfig(void)
{
	CLog *log = CLog::Instance();
	if (appSettings.logging.logToFile)
		log->SetFile((Paths::GetProfileDir() + "\\" + ChangeFileExt(ExtractFileName(Application->ExeName), ".log")).c_str());
	else
		log->SetFile("");
	log->SetFlush(appSettings.logging.flush);
	log->SetMaxFileSize(appSettings.logging.maxFileSize);
	log->SetLogRotateCnt(appSettings.logging.logRotate);
}

void TfrmMain::SetSpeedDial(bool visible)
{
	UpdateBtnConsole();
	UpdateSize();
}

void TfrmMain::ToggleSpeedDial(void)
{
	appSettings.frmMain.bSpeedDialVisible = !appSettings.frmMain.bSpeedDialVisible;
	if (appSettings.frmMain.expandingPosLeftOffset != 0)
	{
		if (appSettings.frmMain.bSpeedDialVisible)
		{
			this->Left = this->Left + appSettings.frmMain.expandingPosLeftOffset;
		}
		else
		{
			this->Left = this->Left - appSettings.frmMain.expandingPosLeftOffset;
		}
	}
	if (appSettings.frmMain.expandingPosTopOffset != 0)
	{
		if (appSettings.frmMain.bSpeedDialVisible)
		{
			this->Top = this->Top + appSettings.frmMain.expandingPosLeftOffset;
		}
		else
		{
			this->Top = this->Top - appSettings.frmMain.expandingPosLeftOffset;
		}
	}
	SetSpeedDial(appSettings.frmMain.bSpeedDialVisible);
}

void __fastcall TfrmMain::cbCallURIKeyPress(TObject *Sender, char &Key)
{
	Call* call = Calls::GetCurrentCall();

	if (Key == VK_RETURN)
	{
		if (call == NULL || call->isStream)
		{
			AnsiString target = cbCallURI->Text.Trim();
			if (target != "")
			{
				unsigned int callId;
				MakeCall(target, callId);
			}
		}
		if (appSettings.frmMain.bNoBeepOnEnterKey)
		{
			// this was unintentional, but it looks like Windows beep is meaning that [Enter] is not accepted by the control
			Key = NULL;
		}
		return;
	}

	if (call && !call->isStream)
	{
		const char* dtmfKeys = "01234567890*#ABCDabcd";
		if (strchr(dtmfKeys, Key))
		{
			if (call->connected || call->progress)
			{
				UA->SendDigit(call->uid, toupper(Key));
			}
		}
	}

	if (appSettings.Scripts.onDial != "")
	{
		AnsiString asScriptFile;
		bool handled = true;
		asScriptFile.sprintf("%s\\scripts\\%s", Paths::GetProfileDir().c_str(), appSettings.Scripts.onDial.c_str());
		RunScriptFile(SCRIPT_SRC_ON_DIAL, Key, asScriptFile.c_str(), handled);
	}
}
//---------------------------------------------------------------------------

void __fastcall TfrmMain::btnBackspaceClick(TObject *Sender)
{
	CallNumberBackspace();
}
//---------------------------------------------------------------------------

void __fastcall TfrmMain::btnBackspaceMouseDown(TObject *Sender,
      TMouseButton Button, TShiftState Shift, int X, int Y)
{
	tmrBackspace->Enabled = true;
}
//---------------------------------------------------------------------------

void __fastcall TfrmMain::btnBackspaceMouseUp(TObject *Sender,
	  TMouseButton Button, TShiftState Shift, int X, int Y)
{
	tmrBackspace->Enabled = false;
}
//---------------------------------------------------------------------------

void TfrmMain::CallNumberBackspace(void)
{
	cbCallURI->Text = cbCallURI->Text.SubString(1, cbCallURI->Text.Length() - 1);
	cbCallURI->SelStart = cbCallURI->Text.Length();
	PhoneInterface::UpdateCallState(Calls::CountCalls()?1:0, cbCallURI->Text.c_str());
}

void __fastcall TfrmMain::tmrBackspaceTimer(TObject *Sender)
{
	CallNumberBackspace();
}

//---------------------------------------------------------------------------

// Levels of the current call drive both volume meters; no call means silence
void __fastcall TfrmMain::tmrLevelTimer(TObject *Sender)
{
	int rxPeak = 0;
	int txPeak = 0;
	float rxRms = 0;
	float txRms = 0;
	if (!Ua::Instance().GetCallAudioLevels(Calls::GetCurrentCallUid(), rxPeak, rxRms, txPeak, txRms))
	{
		rxPeak = 0;
		txPeak = 0;
		rxRms = 0;
		txRms = 0;
	}
	double dtSec = tmrLevel->Interval / 1000.0;
	trbarSoftvolMic->SetLevels(txPeak, txRms, dtSec);
	trbarSoftvolSpeaker->SetLevels(rxPeak, rxRms, dtSec);

	// stop once no call is left and the meters have decayed to silence;
	// tmrCallbackPollTimer restarts it on the next call
	if (Calls::Count() == 0 && trbarSoftvolMic->IsSilent() && trbarSoftvolSpeaker->IsSilent())
		tmrLevel->Enabled = false;
}

//---------------------------------------------------------------------------
void __fastcall TfrmMain::OnTrayIconLeftBtnDown(TObject *Sender)
{
	ToggleVisibility();
}
//---------------------------------------------------------------------------

void __fastcall TfrmMain::miMinimizeTrayClick(TObject *Sender)
{
	if (trIcon)
	{
		Visible = false;
		ShowWindow(Application->Handle, SW_HIDE);	// hide taskbar button
	}
	else
	{
		AnsiString msg = "Tray icon is disabled in configuration";
		MessageBox(this->Handle, msg.c_str(), this->Caption.c_str(), MB_ICONINFORMATION);
	}
}
//---------------------------------------------------------------------------

void TfrmMain::ToggleVisibility(void)
{
	if (trIcon == NULL)
	{
    	return;
	}

	Visible = !Visible;
	if (Visible)
	{
		Application->Restore();
		if (appSettings.frmMain.bNoTaskbarButtonRestore == false)
		{
			ShowWindow(Application->Handle, SW_SHOW);	// show taskbar button
		}
		SetActiveWindow (Handle);
		SetForegroundWindow (Handle);
		SetWindowPos (Handle, HWND_TOP, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE);
		FocusCbCallUri();
		frmHistory->SetUpdating(pcMain->ActivePage == tsHistory);
		OnRestore(NULL);
	}
	else
	{
		ShowWindow(Application->Handle, SW_HIDE);	// hide taskbar button
		frmHistory->SetUpdating(false);
	}
}

void TfrmMain::SetTrayIconHint(AnsiString text)
{
	if (trIcon)
	{
		trIcon->SetHint(text);
	}
}

void __fastcall TfrmMain::actExitExecute(TObject *Sender)
{
    Finalize();
	Ua::Instance().Quit();
	Application->Terminate();
	Close();
}
//---------------------------------------------------------------------------

void TfrmMain::AutoAnswer(Call &call)
{
	if (call.autoAnswerCode == 200) {
		if (call.autoAnswerIntercom) {
			LOG("Answering with module %s, device %s\n", appSettings.uaConf.audioCfgPlayIntercom.mod.c_str(), appSettings.uaConf.audioCfgPlayIntercom.dev.c_str());
			UaSetSelfviewParentHandle(GetSelfviewParentHandle());
			UA->Answer(call.uid, appSettings.uaConf.audioCfgPlayIntercom.mod.c_str(), appSettings.uaConf.audioCfgPlayIntercom.dev.c_str(), appSettings.video.enabled, GetDisplayParentHandle());
		} else {
			LOG("Auto-answer\n", call.autoAnswerCode);
			Answer(call.uid);
		}
		if (appSettings.trayNotifier.hideWhenAnsweringCallAutomatically)
		{
			frmTrayNotifier->HideWindow();
		}
	} else if (call.autoAnswerCode >= 400) {
		LOG("Auto-answer (DND) with SIP code = %d\n", call.autoAnswerCode);
		UA->Hangup(call.uid, call.autoAnswerCode, call.autoAnswerReason);
		if (&call == Calls::GetCurrentCall())
		{
			lbl2ndParty->Caption = "";
			lbl2ndPartyDesc->Caption = "";
			lblCallState->Caption = "";
		}
		// the call stays an incoming one (history entry, number); disconnecting: it is not a missed call
		call.disconnecting = true;
		call.progress = false;
		call.connected = false;
		if (appSettings.trayNotifier.hideWhenAnsweringCallAutomatically)
		{
			frmTrayNotifier->HideWindow();
		}
	}
}

void __fastcall TfrmMain::tmrAutoAnswerTimer(TObject *Sender)
{
	TTimer *tmr = dynamic_cast<TTimer*>(Sender);
	assert(tmr);
	tmr->Enabled = false;

	Call *call = Calls::FindByAutoAnswerTimer(tmr);
	if (call)
		AutoAnswer(*call);
}
//---------------------------------------------------------------------------

void __fastcall TfrmMain::edTransferKeyPress(TObject *Sender, char &Key)
{
	if (Key == VK_RETURN)
	{
		if (appSettings.frmMain.bNoBeepOnEnterKey)
		{
			Key = NULL;
		}	
		if (edTransfer->Text == asTransferHint || edTransfer->Text == "")
			return;
		Call *call = Calls::GetCurrentCall();
		if (call)
		{
			UA->Transfer(call->uid, edTransfer->Text);
		}
	}
}
//---------------------------------------------------------------------------

void __fastcall TfrmMain::WMCopyData(TWMCopyData& Message)
{
    char *data = new char [Message.CopyDataStruct->cbData+1];
	memcpy(data, Message.CopyDataStruct->lpData, Message.CopyDataStruct->cbData);
    data[Message.CopyDataStruct->cbData] = '\0';
    CommandLine::Instance().Execute(data, Message.CopyDataStruct->cbData/CommandLine::MAX_CMD_PARAM_LEN);
    delete[] data;

    HandleCommandLine();

    Message.Result = 1; // send sth back
}

void __fastcall TfrmMain::WMHotKey(TWMHotKey &Message)
{
	TForm::Dispatch(&Message);
#if 1
	LOG("WMHotKey: Message.Hotkey = %d\n", static_cast<int>(Message.HotKey));
#endif
	const HotKeyConf* cfg = hotKeys.FindGlobal(Message.HotKey);
	if (IsWin7OrLater() == false)
	{
		// MOD_NOREPEAT not supported, use own antirepeat
		if (cfg == lastHotkey)
		{
			// anti-repeat
			return;
		}
		lastHotkey = cfg;
	}
	if (cfg)
	{
		LOG("Received hotkey: %s -> action: %s\n", cfg->GetDescription().c_str(), Action::getTypeDescription(cfg->action.type));
		ExecAction(cfg->action);
		if (IsWin7OrLater() == false)
		{
			tmrAntirepeat->Enabled = false;
			tmrAntirepeat->Enabled = true;
		}
	}
}

void TfrmMain::HandleCommandLine(void)
{
	CommandLine &cmd = CommandLine::Instance();
	if (cmd.action == CommandLine::ACTION_NONE)
	{
		return;
	}
	CommandLine::Action action = cmd.action;
	cmd.action = CommandLine::ACTION_NONE;	// clear immediately - executing script inside might take a long time

	LOG("Handling command line\n");
	if (action == CommandLine::ACTION_HANGUP)
	{
		LOG("action = HANGUP\n");
		Call* call = Calls::GetCurrentCall();
		if (call)
		{
			Hangup(call->uid);
		}
	}
	else if (action == CommandLine::ACTION_ANSWER)
	{
		LOG("action = ANSWER\n");
		Call* call = Calls::GetCurrentCall();
		if (call)
		{
			Answer(call->uid);
		}
	}
	else if (action == CommandLine::ACTION_CALL)
	{
		AnsiString target = cmd.asTarget.Trim();
		LOG("action = CALL, target = %s\n", target.c_str());
		if (target != "")
		{
			unsigned int callUid;
			MakeCall(target, callUid);
		}
		else
		{
			if (target == "")
			{
				LOG("Cannot make call - empty target\n");
			}
			else
			{
				LOG("Cannot make call - call is already active\n");
			}
		}
	}
	else if (action == CommandLine::ACTION_SHOWWINDOW)
	{
		LOG("action = SHOWWINDOW\n");
		if (!Visible) {
			Visible = true;
			Application->Restore();
			ShowWindow(Application->Handle, SW_SHOW);	// show taskbar button
		}
		SetActiveWindow (Handle);
		SetForegroundWindow (Handle);
		SetWindowPos (Handle, HWND_TOP, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE);
		FocusCbCallUri();
	}
	else if (action == CommandLine::ACTION_APP_QUIT)
	{
		LOG("action = APP_QUIT\n");	
    	actExit->Execute();
	}
	else if (action == CommandLine::ACTION_PROGRAMMABLE_BTN)
	{
		LOG("action = PROGRAMMABLE_BTN\n");	
		ProgrammableButtonClick(cmd.programmableBtnId);
	}
	else if (action == CommandLine::ACTION_RECORD_START)
	{
		Call* call = Calls::GetCurrentCall();
		if (call)
		{
			StartRecording(*call);
		}
	}
	else if (action == CommandLine::ACTION_RECORD_PAUSE)
	{
		Call* call = Calls::GetCurrentCall();
		if (call)
		{
			if (call->recording)
			{
				LOG("Pause recording\n");
				UA->RecordPause(call->uid);
			}
			else
			{
				LOG("RECORD_PAUSE: not recording\n");
			}
		}
		else
		{
			LOG("RECORD_PAUSE: no current call\n");
		}
	}
	else if (action == CommandLine::ACTION_SCRIPT)
	{
		LOG("Command line script:\n%s\n", cmd.script.c_str());
		if (appSettings.Integration.bAcceptCommandLineScript == false)
		{
			LOG("Script processing from command line is not enabled in configuration!\n");
			return;
		}
		bool breakReq = false;
		bool handled = false;
		RunScript(SCRIPT_SRC_COMMAND_LINE, 0, cmd.script, breakReq, handled);
	}
	else if (action == CommandLine::ACTION_SCRIPT_FILE)
	{
		LOG("Command line script file:\n%s\n", cmd.script.c_str());
		if (appSettings.Integration.bAcceptCommandLineScript == false)
		{
			LOG("Script processing from command line is not enabled in configuration!\n");
			return;
		}
		bool breakReq = false;
		bool handled = false;
		AnsiString asScriptFile;
		asScriptFile.sprintf("%s\\scripts\\%s", Paths::GetProfileDir().c_str(), cmd.scriptFile.c_str());
		RunScriptFile(SCRIPT_SRC_COMMAND_LINE, 0, asScriptFile, breakReq, handled);
	}
	else
	{
    	LOG("Unhandled action type!\n");
	}
}

void TfrmMain::ProgrammableButtonClick(int buttonId)
{
	TProgrammableButton* btn = buttons.GetBtn(buttonId);
	if (btn)
		btn->OnClick(btn);
}

void TfrmMain::StartRing(const Call &call, AnsiString wavFile)
{
	UA->StartRing(call.uid, wavFile);
	PhoneInterface::UpdateRing(1);
}

AnsiString TfrmMain::RingFile(AnsiString alertInfo, AnsiString contactRing)
{
	if (contactRing != "")
	{
		AnsiString fileFull;
		fileFull.sprintf("%s\\%s", Paths::GetProfileDir().c_str(), contactRing.c_str());
		if (FileExists(fileFull))
			return contactRing;
	}

	alertInfo = LowerCase(alertInfo);
	AnsiString needle = "bellcore-dr";
	int pos = alertInfo.Pos(needle);
	if (pos && pos < alertInfo.Length())
	{
		char c = alertInfo[pos + needle.Length()];
		c -= '0';
		if (c >=1 && c <= 8)
		{
			AnsiString file = appSettings.Ring.bellcore[c-1];
			if (file != "")
			{
				AnsiString fileFull;
				fileFull.sprintf("%s\\%s", Paths::GetProfileDir().c_str(), file.c_str());
				if (FileExists(fileFull))
					return file;
			}
		}
	}
	return appSettings.Ring.defaultRing;
}

void __fastcall TfrmMain::FormKeyDown(TObject *Sender, WORD &Key,
      TShiftState Shift)
{
#if 0
	LOG("FormKeyDown: Key = %d, CTRL = %d, SHIFT = %d, ALT = %d\n",
		Key,
		Shift.Contains(ssCtrl), Shift.Contains(ssShift), Shift.Contains(ssAlt));
#endif
	const HotKeyConf* cfg = hotKeys.Find(appSettings.hotKeyConf, Key, Shift, false);
	if (cfg == lastHotkey)
	{
		// anti-repeat
		return;
	}
	lastHotkey = cfg;
	if (cfg)
	{
		LOG("Received hotkey: %s -> action: %s\n", cfg->GetDescription().c_str(), Action::getTypeDescription(cfg->action.type));
		ExecAction(cfg->action);
		tmrAntirepeat->Enabled = false;
		tmrAntirepeat->Enabled = true;
	}
}
//---------------------------------------------------------------------------

void TfrmMain::ExecAction(const struct Action& action)
{
	switch (action.type)
	{
	case Action::TYPE_NONE:
		break;
	case Action::TYPE_SHOWHIDE:
		ToggleVisibility();
		break;
	case Action::TYPE_BUTTON:
		if (action.id >= 0)
		{
			TProgrammableButton* btn = buttons.GetBtn(action.id);
			if (btn)
				btn->OnClick(btn);
		}
		break;
	case Action::TYPE_ANSWER: {
		Call* call = Calls::GetCurrentCall();
		if (call)
		{
			Answer(call->uid);
		}
		break;
	}
	case Action::TYPE_HANGUP: {
		Call* call = Calls::GetCurrentCall();
		if (call)
		{
			Hangup(call->uid);
		}
		break;
	}
	case Action::TYPE_REDIAL:
		Redial();
		break;
	case Action::TYPE_CALL_CLIPBOARD:
		{
			AnsiString target = CleanNumber(Clipboard()->AsText);
			if (target != "")
			{
				unsigned int callUid;
				MakeCall(target, callUid);
			}
		}
		break;
	case Action::TYPE_SHOWHIDE_SIDECAR:
		ToggleSpeedDial();
		break;
	case Action::TYPE_ANSWER_HANGUP: {
		// answer incoming call, hangup if call state is other
		Call* call = Calls::GetCurrentCall();
		if (call)
		{
			if (call->GetState() == Callback::CALL_STATE_INCOMING)
				Answer(call->uid);
			else
				Hangup(call->uid);
		}
		break;
	}
	case Action::TYPE_ACCOUNT:
		SetCurrentAccount(action.id);
		break;
	case Action::TYPE_NEXT_ACCOUNT: {
		const std::vector<UaConf::Account> &accounts = appSettings.uaConf.accounts;
		int current = appSettings.GetCurrentAccountId();
		for (unsigned int i=1; i<accounts.size(); i++)
		{
			int id = (current + i) % accounts.size();
			if (accounts[id].enabled)
			{
				SetCurrentAccount(id);
				break;
			}
		}
		break;
	}
	case Action::TYPE_SCRIPT_FILE:
		if (action.scriptFile != "")
		{
			AnsiString asScriptFile;
			bool handled = true;
			asScriptFile.sprintf("%s\\scripts\\%s", Paths::GetProfileDir().c_str(), action.scriptFile.c_str());
			frmMain->RunScriptFile(SCRIPT_SRC_HOTKEY, -1, asScriptFile.c_str(), handled);
		}
		break;
	default:
		break;
	}
}

void __fastcall TfrmMain::tmrAntirepeatTimer(TObject *Sender)
{
	tmrAntirepeat->Enabled = false;
	lastHotkey = NULL;
}
//---------------------------------------------------------------------------

/** Notify on contacts update to invalidate current note window
*/
void TfrmMain::obsUpdate(Observable* o, Argument * arg)
{
	frmContactPopup->InvalidateData();
	lastContactEntry = NULL;
	frmContactPopup->Close();
}

void TfrmMain::OnPhoneKey(int keyCode, int state)
{
	if (state == 0 && keyCode != KEY_HOOK)
	{
		return;
	}

	switch (keyCode)
	{
	case KEY_HOOK:
		if (state == 1)
		{
			Call* call = Calls::GetCurrentCall();
			if (call)
				Hangup(call->uid);
		}
		else
		{
			Call* call = Calls::GetCurrentCall();
			if (call)
				Answer(call->uid);
		}
		break;
	case KEY_0:
	case KEY_1:
	case KEY_2:
	case KEY_3:
	case KEY_4:
	case KEY_5:
	case KEY_6:
	case KEY_7:
	case KEY_8:
	case KEY_9:
		Dial('0' + keyCode - KEY_0);
		break;
	case KEY_STAR:
		Dial('*');
		break;
	case KEY_HASH:
		Dial('#');
		break;
	case KEY_OK: {
		Call* call = Calls::GetCurrentCall();	
		if (call == NULL || call->isStream)
		{
			AnsiString target = cbCallURI->Text.Trim();
			if (target != "")
			{
				unsigned int callUid;
				MakeCall(target, callUid);
			}
		}
		break;
	}
	case KEY_C: {
		Call* call = Calls::GetCurrentCall();
		if (call && call->incoming && !call->connected)
		{
			Hangup(call->uid);
		}
		else
		{
			CallNumberBackspace();
		}
		break;
	}
	case KEY_APP: {
		ToggleVisibility();
		break;
	}
	case KEY_CALL_MAKE_ANSWER: {
		btnMakeCallClick(NULL);
		break;
	}
	case KEY_CALL_HANGUP: {
		btnHangupClick(NULL);
		break;
	}
	case KEY_MUTE_TOGGLE: {
		Call* call = Calls::GetCurrentCall();
		if (call)
		{
			call->setMute(!call->mute);
		}
		break;
	}
	case KEY_VOICEMAIL: {
		// call to number from first found MWI key
		bool found = false;
		for (unsigned int i=0; i<buttons.btnConf.size(); i++)
		{
			const ButtonConf &cfg = buttons.btnConf[i];
			if (cfg.type == Button::MWI)
			{
				if (cfg.number != "")
				{
					unsigned int callUid;
					LOG("Received VOICEMAIL key code from plugin, calling number from the first MWI button = %s\n", cfg.number.c_str());
					MakeCall(cfg.number.c_str(), callUid);
					found = true;
					break;
				}
			}
		}
		if (!found)
		{
			LOG("Received VOICEMAIL key code from plugin, but MWI button with number to call is not found\n");
		}
		break;
	}
	default:
		break;
	}
}

int TfrmMain::StartStream(AnsiString target, AnsiString file, AnsiString codec, unsigned int ptime, unsigned int &callUid)
{
	callUid = Call::INVALID_UID;
	if (uaDisabled || appState == Callback::APP_INIT_FAILED || appState == Callback::APP_START_FAILED)
	{
		LOG("Cannot start streaming: user agent is not running\n");
		return -1;
	}
	AnsiString targetError = PluginV2Methods::CheckStreamTarget(target);
	if (targetError != "")
	{
		LOG("Cannot start streaming to \"%s\": %s\n", target.c_str(), targetError.c_str());
		return -1;
	}
	if (ptime == 0)
		ptime = 20;
	if (ptime < 10 || ptime > 120)
	{
		LOG("Cannot start streaming: ptime %u out of range 10...120\n", ptime);
		return -1;
	}
	if (codec == "")
		codec = "PCMA";

	Call* newCall = Calls::Alloc();
	Call& call = *newCall;
	call.isStream = true;
	call.timestamp = Now();
	call.incoming = false;
	call.uri = target.Trim();
	call.initialTarget = call.uri;
	call.peerName = (file != "") ? ExtractFileName(file) : AnsiString("");
	call.streamFile = file;
	call.streamCodec = codec;
	call.accountId = -1;
	call.SetInitialState(Callback::CALL_STATE_OUTGOING);

	int btnId;
	if (Calls::AssignLineButton(newCall, true, btnId) != 0)
	{
		LOG("Cannot start streaming to %s: no free LINE button\n", call.uri.c_str());
		Calls::RemoveByUid(newCall->uid);
		return -1;
	}
	callUid = call.uid;
	LOG("Starting stream %u to %s, source: %s, codec %s, ptime %u\n", callUid, call.uri.c_str(),
		(file != "") ? file.c_str() : "audio input", codec.c_str(), ptime);
	if (newCall == Calls::GetCurrentCall())
		UpdateMainCallDisplay();
	UA->PagingTx(callUid, call.uri, file, codec, ptime);
	return 0;
}

int TfrmMain::OnPhonePagingTx(const char* target, const char* filename, const char* codecname)
{
	/** \todo plugins: ptime selection for paging */
	unsigned int callUid;
	return StartStream(target, filename, codecname, 20, callUid);
}

int TfrmMain::OnPluginPagingTx(AnsiString target, AnsiString file, AnsiString codec, unsigned int ptime, unsigned int &callUid)
{
	if (StartStream(target, file, codec, ptime, callUid) != 0)
		return TSIP_ERR_NOT_AVAILABLE;
	return TSIP_OK;
}

void TfrmMain::OnPhoneClearDial(void)
{
	cbCallURI->Text = "";
}

int TfrmMain::OnGetNumberDescription(const char* number, char* description, int descriptionSize)
{
	AnsiString desc = OnGetContactName(number);
	if (descriptionSize > 0)
	{
		snprintf(description, descriptionSize, "%s", desc.c_str());
		description[descriptionSize-1] = '\0';
	}
	return 0;
}

void __fastcall TfrmMain::FormCloseQuery(TObject *Sender, bool &CanClose)
{
	// Remy: TApplication already catches the WM_ENDSESSION message to set the Application->Terminated property to true.
	// not quite?
	if (Application->Terminated)
	{
		Finalize();
	}
}
//---------------------------------------------------------------------------

void __fastcall TfrmMain::WMEndSession(TWMEndSession &Msg)
{
	if (Msg.EndSession)
	{
    	Finalize();
	}
}

void __fastcall TfrmMain::actContactsCsvImportExecute(TObject *Sender)
{
	//openDialogCsv->InitialDir = appSettings.Editor.asDefaultDir;
	openDialog->Filter = "CSV files (*.csv)|*.csv|All files (*.*)|*.*";
	openDialog->Title = "Open CSV file";
	if (openDialog->Execute())
	{
		if (frmContactsCsvImport == NULL)
		{
			Application->CreateForm(__classid(TfrmContactsCsvImport), &frmContactsCsvImport);
		}
		frmContactsCsvImport->Load(openDialog->FileName, &contacts);
		if (frmContactsCsvImport->ModalResult == mrOk)
		{
			contacts.Update();
			contacts.Write();
			history.RefreshContactNames();
		}
	}
}
//---------------------------------------------------------------------------

void __fastcall TfrmMain::pcMainChange(TObject *Sender)
{
	frmHistory->SetUpdating(pcMain->ActivePage == tsHistory);
	PhoneInterface::OnMainPageChanged();
}
//---------------------------------------------------------------------------

void TfrmMain::SetNotificationIcon(bool state)
{
	if (trIcon == NULL)
		return;
	if (state == notificationIconState || useOwnTrayIcon || errorIconState /* higher priority */)
		return;
	if (state)
	{
		trIcon->SetIcon(imgListIcons, 0);
	}
	else
	{
		trIcon->SetIcon(Application->Icon);
	}
	notificationIconState = state;
}

void TfrmMain::SetErrorIcon(bool state)
{
	if (trIcon == NULL)
		return;
	if (state == errorIconState || useOwnTrayIcon)
		return;
	if (state)
	{
		trIcon->SetIcon(imgListIcons, 1);
	}
	else
	{
		trIcon->SetIcon(Application->Icon);
	}
	errorIconState = state;	
}

void __fastcall TfrmMain::FormShow(TObject *Sender)
{
	SetNotificationIcon(false);
	if (frmButtonContainers[BUTTON_CONTAINER_MAIN])
	{
		// border style / window state may have changed
		frmButtonContainers[BUTTON_CONTAINER_MAIN]->UpdateWindowShape();
	}
}
//---------------------------------------------------------------------------

void __fastcall TfrmMain::FormMouseActivate(TObject *Sender,
      TMouseButton Button, TShiftState Shift, int X, int Y, int HitTest,
      TMouseActivate &MouseActivate)
{
	SetNotificationIcon(false);
}
//---------------------------------------------------------------------------


void __fastcall TfrmMain::tmrScriptTimer(TObject *Sender)
{
	tmrScript->Enabled = false;
	if (appSettings.Scripts.onTimer != "")
	{
		AnsiString asScriptFile;
		bool handled = true;
		asScriptFile.sprintf("%s\\scripts\\%s", Paths::GetProfileDir().c_str(), appSettings.Scripts.onTimer.c_str());
		RunScriptFile(SCRIPT_SRC_ON_TIMER, -1, asScriptFile.c_str(), handled, false);
		tmrScript->Enabled = !appFinalized;
	}
	// timer disables itself if onTimer script is not configured
}
//---------------------------------------------------------------------------

void __fastcall TfrmMain::trbarSoftvolMicChange(TObject *Sender)
{
	VolumeSlider* tr = trbarSoftvolMic;
	AnsiString asHint;
	appSettings.uaConf.audioSoftVol.tx = tr->Max - tr->Position + tr->Min;
	asHint.sprintf("%d%%", appSettings.uaConf.audioSoftVol.tx*100/128);
	tr->Hint = asHint;
	UA->UpdateVolume();
}
//---------------------------------------------------------------------------

void __fastcall TfrmMain::trbarSoftvolSpeakerChange(TObject *Sender)
{
	VolumeSlider* tr = trbarSoftvolSpeaker;
	AnsiString asHint;
	appSettings.uaConf.audioSoftVol.rx = tr->Max - tr->Position + tr->Min;
	asHint.sprintf("%d%%", appSettings.uaConf.audioSoftVol.rx*100/128);
	tr->Hint = asHint;
	UA->UpdateVolume();
}
//---------------------------------------------------------------------------

void __fastcall TfrmMain::btnResetMicVolumeClick(TObject *Sender)
{
	trbarSoftvolMic->Position = trbarSoftvolMic->Max + trbarSoftvolMic->Min - 128;
}
//---------------------------------------------------------------------------

void __fastcall TfrmMain::btnResetSpeakerVolumeClick(TObject *Sender)
{
	trbarSoftvolSpeaker->Position = trbarSoftvolSpeaker->Max + trbarSoftvolSpeaker->Min - 128;
}
//---------------------------------------------------------------------------

void TfrmMain::SetKioskMode(bool state)
{
	if (state)
	{
		this->Menu = NULL;
		this->StatusBar->Visible = false;
		this->BorderStyle = bsNone;
		//this->Align = alClient;
		//Refresh();
		this->WindowState = wsMaximized;
		this->BringToFront();
		this->Left = 0;
		this->Top = 0;
		this->ClientWidth = Screen->Width;
		this->ClientHeight = Screen->Height;
	}
	else
	{
		if (appSettings.frmMain.bHideMainMenu == false)
		{
			this->Menu = MainMenu;
		}
		if (appSettings.frmMain.bHideStatusBar == false)
		{
			this->StatusBar->Visible = true;
		}
		if (appSettings.frmMain.bBorderless == false)
		{
			this->BorderStyle = bsSingle;
		}
		SetSpeedDial(true);
    }
	if (frmButtonContainers[BUTTON_CONTAINER_MAIN])
	{
		// border style / window state may have changed
		frmButtonContainers[BUTTON_CONTAINER_MAIN]->UpdateWindowShape();
	}
}

void __fastcall TfrmMain::miClearCallsHistoryClick(TObject *Sender)
{
	if (MessageBox(this->Handle, "Delete call history?",
		this->Caption.c_str(), MB_YESNO | MB_DEFBUTTON2 | MB_ICONEXCLAMATION) == IDYES)
	{
		cbCallURI->Clear();
		history.Clear();
		history.Write();
	}
}
//---------------------------------------------------------------------------

void __fastcall TfrmMain::tmrClearCallStateTimer(TObject *Sender)
{
	tmrClearCallState->Enabled = false;
	lbl2ndParty->Caption = "";
	lbl2ndPartyDesc->Caption = "";
	lblCallState->Caption = "";
}
//---------------------------------------------------------------------------

void __fastcall TfrmMain::miPublishClick(TObject *Sender)
{
	ShowPublishDialog(this);
}

void __fastcall TfrmMain::miScriptingClick(TObject *Sender)
{
	TfrmLuaScript *frmLuaScript = new TfrmLuaScript(this);
	frmLuaScript->Show();
	// frmLuaScript is self-deleting with caFree
}
//---------------------------------------------------------------------------

void __fastcall TfrmMain::miTroubleshootingClick(TObject *Sender)
{
    Troubleshooting::Update();
	if (Troubleshooting::getItems().empty())
	{
		MessageBox(this->Handle, "No issues detected", this->Caption.c_str(), MB_ICONINFORMATION);
	}
	else
	{
		if (frmTroubleshooting == NULL)
			Application->CreateForm(__classid(TfrmTroubleshooting), &frmTroubleshooting);			
		frmTroubleshooting->ShowModal();
	}
}
//---------------------------------------------------------------------------

void __fastcall TfrmMain::tmrScript2Timer(TObject *Sender)
{
	tmrScript2->Enabled = false;
	if (appSettings.Scripts.onTimer2 != "")
	{
		AnsiString asScriptFile;
		bool handled = true;
		asScriptFile.sprintf("%s\\scripts\\%s", Paths::GetProfileDir().c_str(), appSettings.Scripts.onTimer2.c_str());
		RunScriptFile(SCRIPT_SRC_ON_TIMER, -1, asScriptFile.c_str(), handled, false);
		tmrScript2->Enabled = !appFinalized;
	}
	// timer2 disables itself if onTimer script is not configured
}
//---------------------------------------------------------------------------


void __fastcall TfrmMain::miMessagesClick(TObject *Sender)
{
	TfrmMessage *frmMessage = new TfrmMessage(NULL);
	frmMessage->Show();
}
//---------------------------------------------------------------------------

void __fastcall TfrmMain::miSettingsPatchClick(TObject *Sender)
{
	if (frmSettingsPatch == NULL)
		Application->CreateForm(__classid(TfrmSettingsPatch), &frmSettingsPatch);
	frmSettingsPatch->Caption = "Patch/update main settings";
	frmSettingsPatch->onUpdateSettings = UpdateSettingsFromJson;
	frmSettingsPatch->ShowModal();
}
//---------------------------------------------------------------------------

void __fastcall TfrmMain::miPatchButtonSettingsClick(TObject *Sender)
{
	if (frmSettingsPatch == NULL)
		Application->CreateForm(__classid(TfrmSettingsPatch), &frmSettingsPatch);
	frmSettingsPatch->Caption = "Patch/update button settings";
	frmSettingsPatch->onUpdateSettings = UpdateButtonsFromJson;
	frmSettingsPatch->ShowModal();
}
//---------------------------------------------------------------------------

void __fastcall TfrmMain::miImportContactsFromXmlClick(TObject *Sender)
{
	if (MessageBox(this->Handle,
		"This function reads contacts from XML file with popular Yealink-like format.\r\n"
        "Current contacts would be completely overwritten.\r\n"
		"Continue?",
		"XML import", MB_YESNO | MB_DEFBUTTON2 | MB_ICONEXCLAMATION) != IDYES)
	{
		return;
	}
	openDialog->Filter = "XML files (*.xml)|*.xml|All files (*.*)|*.*";
	openDialog->Title = "Open XML file";
	if (openDialog->Execute())
	{
		if (contacts.ReadXml(openDialog->FileName) == 0)
		{
			contacts.Write();
		}
		else
		{
			Application->MessageBox("Failed to load contacts", "XML import", MB_ICONSTOP);
		}
	}
}
//---------------------------------------------------------------------------

void __fastcall TfrmMain::miExportContactsToCsvClick(TObject *Sender)
{
	saveDialogContactsCsv->FileName = "";
	if (saveDialogContactsCsv->Execute())
	{
		if (contacts.WriteCsv(saveDialogContactsCsv->FileName) != 0)
		{
			Application->MessageBox("Failed to write CSV file", "CSV export", MB_ICONSTOP);
		}
	}
}
//---------------------------------------------------------------------------

void __fastcall TfrmMain::miRefreshTranslationFromFileClick(TObject *Sender)
{
	LoadTranslation();
}
//---------------------------------------------------------------------------

void TfrmMain::LoadTranslation(void)
{
	int status = LoadTranslations(appSettings.Translation.language, appSettings.Translation.logMissingKeys);
	if (appSettings.Translation.language != "" && status != 0)
	{
		AnsiString msg;
		msg.sprintf("Failed to load %s translation", appSettings.Translation.language.c_str());
		MessageBox(this->Handle, msg.c_str(), this->Caption.c_str(), MB_ICONEXCLAMATION);
	}
}

/** Auto answer / DND for account: per-account setting if enabled, otherwise global */
bool TfrmMain::IsAutoAnswerEnabled(int accountId)
{
	if (accountId >= 0 && accountId < (int)appSettings.uaConf.accounts.size() &&
		appSettings.uaConf.accounts[accountId].autoAnswer)
	{
		return true;
	}
	return appSettings.uaConf.autoAnswer;
}

void TfrmMain::GetAutoAnswer(int accountId, int &code, AnsiString &reason)
{
	if (accountId >= 0 && accountId < (int)appSettings.uaConf.accounts.size() &&
		appSettings.uaConf.accounts[accountId].autoAnswer)
	{
		const UaConf::Account &acc = appSettings.uaConf.accounts[accountId];
		code = acc.autoAnswerCode;
		reason = acc.autoAnswerReason.c_str();
		return;
	}
	code = appSettings.uaConf.autoAnswerCode;
	reason = appSettings.uaConf.autoAnswerReason.c_str();
}

void TfrmMain::UpdateAutoAnswer(void)
{
	buttons.UpdateAutoAnswer(-1, appSettings.uaConf.autoAnswer, appSettings.uaConf.autoAnswerCode, appSettings.uaConf.autoAnswerReason.c_str());
	for (unsigned int i=0; i<appSettings.uaConf.accounts.size(); i++)
	{
		const UaConf::Account &acc = appSettings.uaConf.accounts[i];
		buttons.UpdateAutoAnswer(i, acc.autoAnswer, acc.autoAnswerCode, acc.autoAnswerReason.c_str());
	}
}

void __fastcall TfrmMain::btnResetMicVolumeMouseUp(TObject *Sender,
      TMouseButton Button, TShiftState Shift, int X, int Y)
{
	ActiveControl = NULL;
}
//---------------------------------------------------------------------------

void __fastcall TfrmMain::btnResetSpeakerVolumeMouseUp(TObject *Sender,
      TMouseButton Button, TShiftState Shift, int X, int Y)
{
	ActiveControl = NULL;	
}


void TfrmMain::ClearLineButton(int btnId)
{
	if (btnId < 0)
		return;

	TProgrammableButton *btn = buttons.GetBtn(btnId);
	if (btn == NULL)
		return;
#if 0
	btn->SetCaption("LINE");
	btn->SetCaption2(Callback::GetCallStateDescription(Callback::CALL_STATE_CLOSED));
#else
	// restore initial button captions
	const ButtonConf &cfg = buttons.btnConf[btnId];
	btn->SetCaption(cfg.caption.c_str());
	btn->SetCaption2(cfg.caption2.c_str());
#endif
}

void TfrmMain::UpdateMainCallDisplay(void)
{
	Call *call = Calls::GetCurrentCall();
	if (call == NULL)
	{
		lblCallState->Caption = "";
		lbl2ndParty->Caption = "";
		lbl2ndPartyDesc->Caption = "";
	}
	else
	{
		if(call->GetState() == Callback::CALL_STATE_CLOSED)
		{
			cbCallURI->Text = "";
		}
		else if (cbCallURI->Text != call->dialString)
		{
			cbCallURI->Text = call->dialString;
		}
		lblCallState->Caption = GetCallStateText(call);
		lbl2ndParty->Caption = GetClip(call->getPeerUri(), appSettings.Display.bUserOnlyClip);
		lastContactEntry = contacts.GetEntry(CleanUri(call->getPeerUri()));
		lbl2ndPartyDesc->Caption = GetCallDisplayName(*call);
		if (lastContactEntry)
		{
			/** \todo popup contact note if clip changes */
		#if 0
			if (appSettings.frmContactPopup.showOnIncoming)
			{
				if (lastContactEntry->note != "")
				{
					ShowContactPopup(lastContactEntry);
				}
			}
		#endif
		}
	}
}

void TfrmMain::UpdateUriOnReinvite(AnsiString &target, AnsiString source)
{
	if (GetClip(target, true) != GetClip(source, true)) {
		target = GetClip(source, appSettings.Display.bUserOnlyClip);
	}
}

void __fastcall TfrmMain::OnRestore(TObject *Sender)
{
	bool monitorFound = false;
	for (int i=0; i<Screen->MonitorCount; i++)
	{
		TMonitor *monitor = Screen->Monitors[i];
		enum { MARGIN = 30 };
		if (
			(Left + Width + MARGIN >= monitor->Left) &&
			(Left - MARGIN <= monitor->Left + monitor->Width) &&
			(Top + 5 >= monitor->Top) &&
			(Top - MARGIN <= monitor->Top + monitor->Height)
			)
		{
			monitorFound = true;
			break;
		}
	}
	if (!monitorFound)
	{
		if (Screen->MonitorCount > 0)
		{
			TMonitor *monitor = Screen->Monitors[0];
			if (monitor)
			{
				LOG("Moving main window to first monitor\n");
				Left = monitor->Left + 50;
				Top = monitor->Top + 50;
			}
		}
	}
}

void __fastcall TfrmMain::cbCallURIChange(TObject *Sender)
{
	Call* call = Calls::GetCurrentCall();
	if (call)
	{
		call->dialString = cbCallURI->Text;
	}
}
//---------------------------------------------------------------------------

void __fastcall TfrmMain::miScriptPluginVariablesClick(TObject *Sender)
{
	if (frmScriptPluginVariables == NULL)
	{
		Application->CreateForm(__classid(TfrmScriptPluginVariables), &frmScriptPluginVariables);
	}
	frmScriptPluginVariables->Show();
}
//---------------------------------------------------------------------------

void __fastcall TfrmMain::miCallCopyClick(TObject *Sender)
{
	if (cbCallURI->SelText.Length())
		Clipboard()->AsText = cbCallURI->SelText;
	else
		Clipboard()->AsText = cbCallURI->Text;
}
//---------------------------------------------------------------------------

void __fastcall TfrmMain::miCallPasteClick(TObject *Sender)
{
	SendMessage(cbCallURI->Handle, WM_PASTE, 0, 0);
}
//---------------------------------------------------------------------------

void __fastcall TfrmMain::miCallPasteAndCallClick(TObject *Sender)
{
	SendMessage(cbCallURI->Handle, WM_PASTE, 0, 0);
	btnMakeCallClick(NULL);
}
//---------------------------------------------------------------------------

void __fastcall TfrmMain::miTransferCopyClick(TObject *Sender)
{
	if (edTransfer->SelText.Length())
		Clipboard()->AsText = edTransfer->SelText;
	else
		Clipboard()->AsText = edTransfer->Text;
}
//---------------------------------------------------------------------------

void __fastcall TfrmMain::miTransferPasteClick(TObject *Sender)
{
	SendMessage(edTransfer->Handle, WM_PASTE, 0, 0);
}
//---------------------------------------------------------------------------

void __fastcall TfrmMain::miTransferPasteAndTransferClick(TObject *Sender)
{
	SendMessage(edTransfer->Handle, WM_PASTE, 0, 0);
	const Call *call = Calls::GetCurrentCall();
	if (call)
	{
		UA->Transfer(call->uid, edTransfer->Text);
	}
}
//---------------------------------------------------------------------------

