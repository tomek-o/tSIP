//---------------------------------------------------------------------------

#ifndef FormMainH
#define FormMainH                                   
//---------------------------------------------------------------------------
#include <Classes.hpp>
#include <Controls.hpp>
#include <StdCtrls.hpp>
#include <Forms.hpp>

#include "Settings.h"
#include "ProgrammableButtons.h"
#include "ScriptContext.h"
#include "PhoneInterface.h"
#include <Menus.hpp>
#include <ActnList.hpp>
#include <ImgList.hpp>
#include <ComCtrls.hpp>
#include <ExtCtrls.hpp>
#include <StdActns.hpp>
#include <Buttons.hpp>
#include "ButtonType.h"
#include "VolumeSlider.h"
#include "common/Observer.h"
#include "common/Mutex.h"
#include <Dialogs.hpp>
#include <list>
#include <string>

class TrayIcon;
class TProgrammableButton;
class ButtonConf;
class PhoneInterface;
struct HotKeyConf;
struct Action;
struct Call;
struct Recorder;

//---------------------------------------------------------------------------
class TfrmMain : public TForm, Observer
{
__published:	// IDE-managed Components
	TStatusBar *StatusBar;
	TPanel *pnlMain;
	TPageControl *pcMain;
	TTabSheet *tsDialpad;
	TTabSheet *tsHistory;
	TMainMenu *MainMenu;
	TMenuItem *miFile;
	TMenuItem *miExit;
	TMenuItem *miView;
	TMenuItem *miViewLog;
	TMenuItem *miSettings;
	TMenuItem *miCommonSettings;
	TMenuItem *miHelp;
	TMenuItem *miAbout;
	TActionList *ActionList;
	TAction *actShowAbout;
	TAction *actShowSettings;
	TAction *actShowLog;
	TFileExit *actFileExit;
	TTimer *tmrStartup;
	TTimer *tmrCallbackPoll;
	TTimer *tmrBackspace;
	TTabSheet *tsContacts;
	TMenuItem *miMinimizeTray;
	TPopupMenu *popupTray;
	TMenuItem *miTrayExit;
	TAction *actExit;
	TImageList *imgListButtons;
	TTimer *tmrAntirepeat;
	TAction *actContactsCsvImport;
	TMenuItem *miImportContactsFromCsv;
	TMenuItem *miExportContactsToCsv;
	TOpenDialog *openDialog;
	TSaveDialog *saveDialogContactsCsv;
	TImageList *imgListIcons;
	TTimer *tmrScript;
	TMenuItem *miClearCallsHistory;
	TTimer *tmrClearCallState;
	TMenuItem *miTools;
	TMenuItem *miScripting;
	TMenuItem *miTroubleshooting;
	TTimer *tmrScript2;
	TMenuItem *miMessages;
	TMenuItem *miSettingsPatch;
	TMenuItem *miPatchButtonSettings;
	TMenuItem *miImportContactsFromXml;
	TMenuItem *miRefreshTranslationFromFile;
	TPanel *pnlCallControls;
	TComboBox *cbCallURI;
	TLabel *lbl2ndPartyDesc;
	TLabel *lbl2ndParty;
	TLabel *lblCallState;
	TSpeedButton *btnBackspace;
	TSpeedButton *btnSpeedDialPanel;
	TSpeedButton *btnHangup;
	TSpeedButton *btnMakeCall;
	TPanel *pnlDialpad;
	TEdit *edTransfer;
	TTimer *tmrLevel;
	TBitBtn *btnResetMicVolume;
	TBitBtn *btnResetSpeakerVolume;
	TMenuItem *miScriptPluginVariables;
	TMenuItem *miSeparatorMessages;
	TMenuItem *miSeparatorSettingsPatch;
	TMenuItem *miSeparatorContactsImport;
	TMenuItem *miSeparatorMaintenance;
	TPopupMenu *popupCbCallUri;
	TMenuItem *miCallCopy;
	TMenuItem *miCallPaste;
	TMenuItem *miCallPasteAndCall;
	TPopupMenu *popupTransfer;
	TMenuItem *miTransferCopy;
	TMenuItem *miTransferPaste;
	TMenuItem *miTransferPasteAndTransfer;
	TMenuItem *miSeparatorPublish;
	void __fastcall FormCreate(TObject *Sender);
	void __fastcall actShowAboutExecute(TObject *Sender);
	void __fastcall actShowSettingsExecute(TObject *Sender);
	void __fastcall FormDestroy(TObject *Sender);
	void __fastcall actShowLogExecute(TObject *Sender);
	void __fastcall tmrStartupTimer(TObject *Sender);
	void __fastcall btnMakeCallClick(TObject *Sender);
	void __fastcall btnHangupClick(TObject *Sender);
	void __fastcall tmrCallbackPollTimer(TObject *Sender);
	void __fastcall btnBackspaceClick(TObject *Sender);
	void __fastcall FormClose(TObject *Sender, TCloseAction &Action);
	void __fastcall edTransferEnter(TObject *Sender);
	void __fastcall btnSpeedDialPanelClick(TObject *Sender);
	void __fastcall cbCallURIKeyPress(TObject *Sender, char &Key);
	void __fastcall btnBackspaceMouseDown(TObject *Sender, TMouseButton Button,
          TShiftState Shift, int X, int Y);
	void __fastcall btnBackspaceMouseUp(TObject *Sender, TMouseButton Button,
          TShiftState Shift, int X, int Y);
	void __fastcall tmrBackspaceTimer(TObject *Sender);
	void __fastcall tmrLevelTimer(TObject *Sender);
	void __fastcall miMinimizeTrayClick(TObject *Sender);
	void __fastcall actExitExecute(TObject *Sender);
	void __fastcall tmrAutoAnswerTimer(TObject *Sender);
	void __fastcall edTransferKeyPress(TObject *Sender, char &Key);
	void __fastcall FormKeyDown(TObject *Sender, WORD &Key, TShiftState Shift);
	void __fastcall tmrAntirepeatTimer(TObject *Sender);
	void __fastcall FormCloseQuery(TObject *Sender, bool &CanClose);
	void __fastcall actContactsCsvImportExecute(TObject *Sender);
	void __fastcall pcMainChange(TObject *Sender);
	void __fastcall FormShow(TObject *Sender);
	void __fastcall FormMouseActivate(TObject *Sender, TMouseButton Button,
          TShiftState Shift, int X, int Y, int HitTest,
          TMouseActivate &MouseActivate);
	void __fastcall tmrScriptTimer(TObject *Sender);
	void __fastcall trbarSoftvolMicChange(TObject *Sender);
	void __fastcall trbarSoftvolSpeakerChange(TObject *Sender);
	void __fastcall btnResetMicVolumeClick(TObject *Sender);
	void __fastcall btnResetSpeakerVolumeClick(TObject *Sender);
	void __fastcall miClearCallsHistoryClick(TObject *Sender);
	void __fastcall tmrClearCallStateTimer(TObject *Sender);
	void __fastcall miScriptingClick(TObject *Sender);
	void __fastcall miPublishClick(TObject *Sender);
	void __fastcall miTroubleshootingClick(TObject *Sender);
	void __fastcall tmrScript2Timer(TObject *Sender);
	void __fastcall miMessagesClick(TObject *Sender);
	void __fastcall miSettingsPatchClick(TObject *Sender);
	void __fastcall miPatchButtonSettingsClick(TObject *Sender);
	void __fastcall miImportContactsFromXmlClick(TObject *Sender);
	void __fastcall miExportContactsToCsvClick(TObject *Sender);
	void __fastcall miRefreshTranslationFromFileClick(TObject *Sender);
	void __fastcall btnResetMicVolumeMouseUp(TObject *Sender, TMouseButton Button,
          TShiftState Shift, int X, int Y);
	void __fastcall btnResetSpeakerVolumeMouseUp(TObject *Sender,
          TMouseButton Button, TShiftState Shift, int X, int Y);
	void __fastcall cbCallURIChange(TObject *Sender);
	void __fastcall miScriptPluginVariablesClick(TObject *Sender);
	void __fastcall miCallCopyClick(TObject *Sender);
	void __fastcall miCallPasteClick(TObject *Sender);
	void __fastcall miCallPasteAndCallClick(TObject *Sender);
	void __fastcall miTransferCopyClick(TObject *Sender);
	void __fastcall miTransferPasteClick(TObject *Sender);
	void __fastcall miTransferPasteAndTransferClick(TObject *Sender);
private:	// User declarations
	VolumeSlider *trbarSoftvolMic;
	VolumeSlider *trbarSoftvolSpeaker;
	static void TranslateForm(void* obj);

	double initialScaling;

	TrayIcon *trIcon;

	void UpdateLogConfig(void);
	void SetSpeedDial(bool visible);
	void UpdateCallHistory(void);
	void ShowTrayNotifier(unsigned int callUid, AnsiString description, AnsiString uri, bool incoming);
	void HideTrayNotifier(void);
	/** \param accountId account to use; -1 (or not available account): current account */
	int MakeCall(AnsiString target, unsigned int &callUid);
	int MakeCallOnAccount(AnsiString target, unsigned int &callUid, int accountId);
	int MakeCallEx(AnsiString target, AnsiString extraHeaderLines, unsigned int &callUid, int accountId = -1);
	void CallNumberBackspace(void);
	void Hangup(unsigned int callUid, int sipCode = 486, AnsiString reason = "Busy Here");
	void Answer(unsigned int callUid);
	std::string OnGetDial(void);
	void OnSetDial(std::string number);
	int OnGetStreamingState(void);
	int OnGetRegistrationState(int accountId);
	void UpdateRegistrationStatus(void);
	void UpdateAccountButtons(void);
	AnsiString GetCallStateText(const Call *call);
	bool IsAutoAnswerEnabled(int accountId);
	void GetAutoAnswer(int accountId, int &code, AnsiString &reason);
public:
	void SetCurrentAccount(int accountId);
private:
	AnsiString GetAccountStateText(int accountId);
	void UpdateAccountsHint(void);
	void FillAccountMenu(TMenuItem *parent);
	void __fastcall miAccountClick(TObject *Sender);
	void __fastcall popupTrayPopup(TObject *Sender);
	void __fastcall StatusBarMouseUp(TObject *Sender, TMouseButton Button, TShiftState Shift, int X, int Y);
	TMenuItem *miTrayAccount;
	TMenuItem *miTrayAccountSeparator;
	TPopupMenu *popupAccount;
	void OnSetTrayIcon(const char* file);
	int OnPluginSendMessageText(const char* dllName, const char* text);
	int OnPluginEnable(const char* dllName, bool state);
	int OnRecordStart(unsigned int callUid, const char* file, int channels, int side, int fileFormat, unsigned int bitrate);
	void OnShowBtnContainerStatusPanel(int id, bool state);
	void OnSetBtnContainerBackground(int id, const char* file);
	void OnDisableBringToFront(bool state);
	void OnSetKeepForeground(bool state);
	void OnPluginSetKeepForeground(bool allowed);
	void UpdateKeepForegroundTimer(void);
	void __fastcall tmrKeepForegroundTimer(TObject *Sender);
	TTimer *tmrKeepForeground;
	bool keepForegroundSuspendedByUi;		///< button container settings dialog, etc.
	bool keepForegroundSuspendedByPlugin;
	void MainMenuShow(bool state);
	void ApplicationShow(bool focused);
	void ApplicationHide(void);
	void ApplicationClose(void);

	bool muteRing;
	void AutoAnswer(Call &call);
	void ProgrammableButtonClick(int buttonId);
	void StartRing(const Call &call, AnsiString wavFile = "ring.wav");
	AnsiString RingFile(AnsiString alertInfo, AnsiString contactRing);
	void Redial(void);
	void HttpQuery(const Call* call);
	void AccessCallUrl(const Call *call);
	void ExecuteApp(AnsiString cmd, AnsiString params);
	void Dial(char digit);
	void DialString(const std::string& digits, bool runScript);
	void StartRecording(Call& call);
	void PollCallbackQueue(void);
	void HandleCommandLine(void);
	void Finalize(void);

	const HotKeyConf *lastHotkey;

	std::list<PhoneInterface *> phones;
	void OnPhoneKey(int keyCode, int state);
	int OnPhonePagingTx(const char* target, const char* filename, const char* codecname);
	/** \brief Start RTP stream (paging TX, call subtype) - needs free LINE button
		(or no call / stream at all in single-call configuration)
		\param file WAV file (full path), empty = default audio source
		\return 0 on success
	*/
	int StartStream(AnsiString target, AnsiString file, AnsiString codec, unsigned int ptime, unsigned int &callUid);
	int OnPluginPagingTx(AnsiString target, AnsiString file, AnsiString codec, unsigned int ptime, unsigned int &callUid);
	void OnPhoneClearDial(void);
	int OnGetNumberDescription(const char* number, char* description, int descriptionSize);

	void ToggleVisibility(void);
	void ToggleSpeedDial(void);
	void RegisterGlobalHotKeys(void);
	void ExecAction(const struct Action& action);
	int RunScript(int srcType, int srcId, AnsiString script, bool &breakRequest, bool &handled);
	// plugin interface v2 Invoke() handlers (main thread)
	void OnPluginGetCalls(PhoneInterface::CallInfoV2List &calls);
	void OnPluginResolvedName(unsigned int callUid, AnsiString name, int priority, AnsiString source);
	/** \brief Name shown for the call: phonebook (priority 100), resolved name (name provider)
		or SIP display name (priority 0) - highest priority non-empty one */
	AnsiString GetCallDisplayName(const Call &call);
	/** \brief Ask name providers (plugins) for the name of the call peer */
	void ResolveCallName(const Call &call);
	int OnPluginMakeCall(AnsiString target, AnsiString extraHeaderLines, unsigned int &callUid, int accountId);
	int OnPluginAnswer(unsigned int callUid);
	int OnPluginHangup(unsigned int callUid, int sipCode, AnsiString reason);
	int RunScript2(const ScriptContext &context, AnsiString script, bool &breakRequest, bool &handled);

	bool notificationIconState;
	void SetNotificationIcon(bool state);
	bool errorIconState;
	void SetErrorIcon(bool state);
	int appState;
	unsigned int appStartFailCount;
	void SetKioskMode(bool state);
	int UpdateSettingsFromJson(AnsiString json);
	void UpdateSettings(const Settings &prev);
	/** \brief Make Windows autostart registration (HKCU Run) match settings */
	void UpdateAutostart(void);
	int UpdateButtonsFromJson(AnsiString json);
	/// \brief Update single button
	int UpdateButtonFromJson(unsigned int btnId, AnsiString json);
	void UpdateAutoAnswer(void);
	void UpdateClip(unsigned int callUid);
	void SetMainWindowLayout(Settings::_frmMain::Layout layout);
	void LoadTranslation(void);
	void UpdateSize(void);
	void UpdateDialpad(void);
	void FocusCbCallUri(void);
	void ApplyPluginAutoload(void);
	void ShowCallOnLineButton(const Call &call);
	void ClearLineButton(int btnId);
	void UpdateMainCallDisplay(void);
	void UpdateUriOnReinvite(AnsiString &target, AnsiString source);
	/** \brief Moving to first monitor if application appears to be on a monitor that is missing */
	void __fastcall OnRestore(TObject *Sender);
	void __fastcall OnTrayIconLeftBtnDown(TObject *Sender);
	void __fastcall WMCopyData(TWMCopyData& msg);
	void __fastcall WMEndSession(TWMEndSession &Msg);	
	void __fastcall WMHotKey(TWMHotKey &Message);
public:		// User declarations
	__fastcall TfrmMain(TComponent* Owner);
	__fastcall ~TfrmMain();
	void OnPhonebookEdit(AnsiString uri);
	/** \brief Open HTTP query URL, substituting [number], [name], [sip_name], [phonebook_name]
		\param uri number/URI of the other party
		\param sipName SIP (or P-Asserted-Identity) display name of the other party, may be empty
	*/
	void OnHttpQuery(AnsiString uri, AnsiString sipName);
	AnsiString OnGetContactName(AnsiString uri);	
	void OnProgrammableBtnClick(int id, TProgrammableButton* btn);
	void OnProgrammableBtnMouseUpDown(int id, TProgrammableButton* btn);
	void OnRestartUa(void);
	void obsUpdate(Observable* o, Argument * arg);
	void RunScriptFile(int srcType, int srcId, AnsiString filename, bool &handled, bool showLog = true);
	void RunScriptFile2(const ScriptContext &context, AnsiString filename, bool &handled, bool showLog = true);
	void SetTrayIconHint(AnsiString text);
	void InitButtons(void);	

#ifndef __CPPCHECK__
	BEGIN_MESSAGE_MAP
		MESSAGE_HANDLER(WM_COPYDATA, TWMCopyData, WMCopyData)
		MESSAGE_HANDLER(WM_ENDSESSION, TWMEndSession, WMEndSession)
		VCL_MESSAGE_HANDLER(WM_HOTKEY, TWMHotKey, WMHotKey)
	END_MESSAGE_MAP(TForm)
#endif	
};
//---------------------------------------------------------------------------
extern PACKAGE TfrmMain *frmMain;
//---------------------------------------------------------------------------
#endif
