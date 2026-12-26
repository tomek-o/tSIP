//---------------------------------------------------------------------------

#include <vcl.h>
#pragma hdrstop

#include "Settings.h"
#include "common\KeybKeys.h"
#include "common\SettingsUtils.h"
#include "ProgrammableButtons.h"
#include "ButtonContainers.h"
#include "AudioModules.h"
#include "Sizes.h"
#include "Branding.h"
#include <algorithm>
#include <json/json.h>

//---------------------------------------------------------------------------

#pragma package(smart_init)

Settings appSettings;

inline void strncpyz(char* dst, const char* src, int dstsize) {
	if (dstsize <= 0)
		return;
	strncpy(dst, src, dstsize);
	dst[dstsize-1] = '\0';
}

Settings::BrandingInitializer::BrandingInitializer(void)
{
	Branding::init();
}

Settings::_frmMain::_frmMain(void):
	iPosX(30),
	iPosY(30),
	collapsedWidth(275), collapsedHeight(429),
	expandedWidth(606), expandedHeight(429),
	expandingPosLeftOffset(0), expandingPosTopOffset(0),
	collapsedCallPanelLeft(0), collapsedCallPanelTop(0), expandedCallPanelLeft(0), expandedCallPanelTop(0),
	callPanelHeight(121),
	collapsedMainPanelLeft(0), collapsedMainPanelTop(0), expandedMainPanelLeft(0), expandedMainPanelTop(0),
	mainPanelHeight(363),
	bWindowMaximized(false),
	bAlwaysOnTop(false),
	bKeepForeground(false),
	bStartMinimizedToTray(false),
	bAutostart(false),
	bSpeedDialVisible(false),
	bUseClientAreaSizes(false),
	bHideCallPanel(false),
	bHideMakeCallButton(false),
	bHideHangupButton(false),
	bHideMainPanel(false),
	bSpeedDialPopupMenu(true),
	bSpeedDialIgnorePresenceNote(false),
	bSpeedDialIgnoreDialogInfoRemoteIdentity(false),
	bSpeedDialKeepPreviousDialogInfoRemoteIdentityIfMissing(false),
	bSpeedDialIgnoreOrClearDialogInfoRemoteIdentityIfTerminated(true),
	dialogInfoPreferredState(_frmMain::DIALOG_INFO_PREFERRED_EARLY),
	bXBtnMinimize(false),
	bRestoreOnIncomingCall(false),
	bSingleInstance(false),
	bNoBeepOnEnterKey(false),
	bHideSettings(false),
	bHideView(false),
	bHideTools(false),
	bHideHelp(false),
	bKioskMode(false),
	bHideStatusBar(false),
	bHideMainMenu(false),
	bHideDialpad(false),
	bBorderless(false),
	bHideSpeedDialToggleButton(false),
	bHideMouseCursor(false),
	bShowWhenAnsweringCall(false),
	bShowWhenMakingCall(false),
	bUseCustomCaption(false),
	customCaption(Branding::appName),
	bUseCustomApplicationTitle(false),
	customApplicationTitle(Branding::appName),
	bShowSettingsIfAccountSettingIsHidden(false),
	bNoTaskbarButtonRestore(false),
	bNoTrayIcon(false),
	layout(LayoutCallControlsSeparate),
	dialComboboxOrder(DialComboboxOrderByNumber)
{
}

Settings::_frmSpeedDial::_frmSpeedDial(void):
	useGrid(true),
	gridSize(_frmSpeedDial::DEFAULT_GRID_SIZE),
	showStatus(false),
	statusPanelHeight(_frmSpeedDial::DEF_STATUS_PANEL_HEIGHT),
	hideEmptyStatus(false),
	dragApplicationWithButtonContainer(false),
	saveAllSettings(false)
{
}

Settings::_frmContactPopup::_frmContactPopup(void):
	showOnIncoming(false),
	showOnOutgoing(false),
	iPosX(100),
	iPosY(100),
	iWidth(400),
	iHeight(140)
{
}

Settings::_Integration::_Integration(void):
	bAddFilterWMCopyData(false),
	asProtocol(Branding::appProto),
	bDoNotUseSipPrefixForDirectIpCalls(false),
	bDoNotPassParametersToPreviousInstance(false),
	bAcceptCommandLineScript(false)
{
}

Settings::_Branding::_Branding(void):
	appUrl(Branding::appUrl)
{
}

Settings::Settings(void)
{
	configWriteAllowed = true;
	currentAccountId = 0;

	Display.bUserOnlyClip = false;
	Display.bDecodeUtfDisplayToAnsi = false;
	Display.bUsePAssertedIdentity = false;

	Ring.defaultRing = "ring.wav";
	for (int i=0; i<sizeof(Ring.bellcore)/sizeof(Ring.bellcore[0]); i++)
	{
		Ring.bellcore[i] = "ring.wav";
	}

	HttpQuery.url = "https://www.google.com/search?q=[number]";
	HttpQuery.openMode = _HttpQuery::openManualOnly;

	SipAccessUrl.accessMode = _SipAccessUrl::accessModeAlwaysPassive;

    Messages.ring = "pluck.wav";

	Scripts.timer = 1000;
	Scripts.timer2 = 1000;

	uaConf.accounts.clear();

	struct UaConf::Account new_acc;
	new_acc.answer_any = true;
	uaConf.accounts.push_back(new_acc);

	ScriptWindow.ClearMruItems();

	buttonContainers.resize(BUTTON_CONTAINER__COUNT);
}

int Settings::GetCurrentAccountId(void) const
{
	const std::vector<UaConf::Account> &accounts = uaConf.accounts;
	if (currentAccountId >= 0 && currentAccountId < (int)accounts.size() && accounts[currentAccountId].enabled)
		return currentAccountId;
	for (unsigned int i=0; i<accounts.size(); i++)
	{
		if (accounts[i].enabled)
			return i;
	}
	return 0;
}

AnsiString Settings::GetAccountDescription(int accountId) const
{
	AnsiString text;
	text.sprintf("#%d: ", accountId + 1);
	if (accountId < 0 || accountId >= (int)uaConf.accounts.size())
	{
		text += "(not configured)";
		return text;
	}
	const UaConf::Account &acc = uaConf.accounts[accountId];
	if (acc.name != "")
		text += acc.name.c_str();
	else
		text.cat_sprintf("%s@%s", acc.user.c_str(), acc.reg_server.c_str());
	return text;
}

AnsiString Settings::GetAccountCallDisplayText(int accountId) const
{
	int enabledCount = 0;
	for (unsigned int i=0; i<uaConf.accounts.size(); i++)
	{
		if (uaConf.accounts[i].enabled)
			enabledCount++;
	}
	if (enabledCount <= 1 || accountId < 0 || accountId >= (int)uaConf.accounts.size())
		return "";
	const UaConf::Account &acc = uaConf.accounts[accountId];
	if (acc.name != "")
		return acc.name.c_str();
	AnsiString text;
	text.sprintf("%s@%s", acc.user.c_str(), acc.reg_server.c_str());
	return text;
}

int Settings::UpdateFromText(AnsiString text)
{
	//ShowMessage(text);
	if (text == "")
		return 3;
	if (text == "{}")
		return 0;

	Json::Value root;   // will contains the root value after parsing.
	Json::Reader reader;

	try
	{
		bool parsingSuccessful = reader.parse( text.c_str(), root );
		if ( !parsingSuccessful )
		{
			return 2;
		}
	}
	catch(...)
	{
		return 1;
	}

	if (root.type() != Json::objectValue)
	{
		return 3;
	}

	// assume this is newest configuration version if version is not present in text
	if (root["info"].type() == Json::nullValue)
	{
		SettingsAppVersion appVersion;
		appVersion.FromAppExe();
		appVersion.ToJson(root["info"]);
	}

	if (!TryUpdateFromJsonValue(root))
	{
		// JSON values of unexpected types (jsoncpp throws): settings may be applied only partially
		return 1;
	}
	return 0;
}

enum SettingsUtils::ReadStatus Settings::Read(AnsiString asFileName)
{
	Json::Value root;   // will contains the root value after parsing.

	enum SettingsUtils::ReadStatus status = SettingsUtils::ReadFileOrBackup(asFileName, root);
	if (status != SettingsUtils::READ_OK && status != SettingsUtils::READ_RECOVERED_FROM_BACKUP)
		return status;
	if (TryUpdateFromJsonValue(root))
		return status;

	// e.g. a value of a wrong type in a file edited by hand (jsoncpp throws): the file is valid JSON, so
	// ReadFileOrBackup did not try the backup - try it now, starting again from the defaults
	if (status == SettingsUtils::READ_OK)
	{
		Json::Value backupRoot;
		if (SettingsUtils::ReadBackupFile(asFileName, backupRoot) == SettingsUtils::READ_OK)
		{
			*this = Settings();
			if (TryUpdateFromJsonValue(backupRoot))
				return SettingsUtils::READ_RECOVERED_FROM_BACKUP;
			// backup is not usable either: main file applied as far as it goes, as without a backup
			*this = Settings();
			TryUpdateFromJsonValue(root);
		}
	}
	// handled like an invalid file by the caller - the application starts, but the file is not overwritten
	return SettingsUtils::READ_PARSE_ERROR;
}

bool Settings::TryUpdateFromJsonValue(const Json::Value &root)
{
	try
	{
		UpdateFromJsonValue(root);
	}
	catch (...)
	{
		return false;
	}
	return true;
}

void Settings::UpdateFromJsonValue(const Json::Value &root)
{
	if (root.type() != Json::objectValue)
		return;

	info.appVersion.FromJson(root["info"]);

	uaConf.fromJson(root["uaConf"], info.appVersion);
	currentAccountId = root.get("currentAccountId", currentAccountId).asInt();

	{
		const Json::Value &accounts = root["Accounts"];
		// without "Accounts" (partial update / patch) the current list is not changed
		unsigned int count = uaConf.accounts.size();
		if (accounts.type() == Json::arrayValue)
			count = 1;
		if (accounts.type() == Json::arrayValue && accounts.size() > 1)
			count = std::min((unsigned int)UaConf::MAX_ACCOUNTS, accounts.size());
		uaConf.accounts.resize(count);
		for (unsigned int i=0; i<std::min(count, accounts.size()); i++)
		{
			const Json::Value &acc = accounts[i];
			struct UaConf::Account new_acc = uaConf.accounts[i];

			new_acc.enabled = acc.get("enabled", new_acc.enabled).asBool();
			new_acc.name = acc.get("name", new_acc.name).asString();
			acc.getBool("autoAnswer", new_acc.autoAnswer);
			acc.getInt("autoAnswerCode", new_acc.autoAnswerCode);
			acc.getString("autoAnswerReason", new_acc.autoAnswerReason);
			new_acc.reg_server = acc.get("reg_server", new_acc.reg_server).asString();
			new_acc.user = acc.get("user", new_acc.user).asString();
			new_acc.display_name = acc.get("display_name", new_acc.display_name).asString();
			new_acc.auth_user = acc.get("auth_user", new_acc.auth_user).asString();
			new_acc.pwd = acc.get("pwd", new_acc.pwd).asString();
			new_acc.cuser = acc.get("cuser", new_acc.cuser).asString();
			UaConf::Account::TRANSPORT_TYPE transport =
				(UaConf::Account::TRANSPORT_TYPE)acc.get("transport", new_acc.transport).asInt();
			if (transport >= 0 && transport < UaConf::Account::TRANSPORT_LIMITER)
			{
				new_acc.transport = transport;
			}
			// do not register by default
			// (long timeout when unregistering from non-existing server, when application is closing
			// or when account settings are changed to valid)
			int reg_expires = acc.get("reg_expires", new_acc.reg_expires).asInt();
			if (reg_expires >= 0 && reg_expires < 14400)
			{
				new_acc.reg_expires = reg_expires;
			}
			new_acc.dtmf_tx_format = acc.get("dtmf_tx_format", new_acc.dtmf_tx_format).asInt();
			new_acc.answer_any = acc.get("answer_any", new_acc.answer_any).asBool();
			new_acc.publish = acc.get("publish", new_acc.publish).asBool();
			int ptime = acc.get("ptime", new_acc.ptime).asInt();
			if (ptime >= UaConf::Account::MIN_PTIME && ptime < UaConf::Account::MAX_PTIME)
			{
				new_acc.ptime = ptime;
			}

			new_acc.hide_reg_server = acc.get("hide_reg_server", new_acc.hide_reg_server).asBool();
			new_acc.hide_user = acc.get("hide_user", new_acc.hide_user).asBool();
			new_acc.hide_display_name = acc.get("hide_display_name", new_acc.hide_display_name).asBool();
			new_acc.hide_auth_user = acc.get("hide_auth_user", new_acc.hide_auth_user).asBool();
			new_acc.hide_pwd = acc.get("hide_pwd", new_acc.hide_pwd).asBool();
			new_acc.hide_cuser = acc.get("hide_cuser", new_acc.hide_cuser).asBool();

			new_acc.stun_server = acc.get("stun_server", new_acc.stun_server).asString();
			new_acc.outbound1 = acc.get("outbound1", new_acc.outbound1).asString();
			transport = (UaConf::Account::TRANSPORT_TYPE)acc.get("outbound1Transport", new_acc.outbound1Transport).asInt();
			if (transport >= 0 && transport < UaConf::Account::TRANSPORT_LIMITER)
			{
				new_acc.outbound1Transport = transport;
			}
			new_acc.outbound2 = acc.get("outbound2", new_acc.outbound2).asString();
			transport = (UaConf::Account::TRANSPORT_TYPE)acc.get("outbound2Transport", new_acc.outbound2Transport).asInt();
			if (transport >= 0 && transport < UaConf::Account::TRANSPORT_LIMITER)
			{
				new_acc.outbound2Transport = transport;
			}

			bool zrtp = false;
			acc.getBool("zrtp", zrtp);
			if (zrtp)
			{
				new_acc.mediaenc = "zrtp";
			}
			else
			{
				acc.getString("mediaenc", new_acc.mediaenc);
			}

			const Json::Value &audio_codecs = acc["audio_codecs"];
			if (audio_codecs.type() == Json::arrayValue)
			{
				new_acc.audio_codecs.resize(audio_codecs.size());
				for (int i=0; i<audio_codecs.size(); i++)
				{
					const Json::Value &codec = audio_codecs[i];
					if (codec.type() == Json::stringValue)
					{
						new_acc.audio_codecs[i] = codec.asString();
					}
				}
			}

			const Json::Value &video_codecs = acc["video_codecs"];
			if (video_codecs.type() == Json::arrayValue)
			{
				new_acc.video_codecs.resize(video_codecs.size());
				for (int i=0; i<video_codecs.size(); i++)
				{
					const Json::Value &codec = video_codecs[i];
					if (codec.type() == Json::stringValue)
					{
						new_acc.video_codecs[i] = codec.asString();
					}
				}
			}

			uaConf.accounts[i] = new_acc;
		}
	}

	{
		const Json::Value &hotkeyConfJson = root["hotkeyConf"];
		if (hotkeyConfJson.type() == Json::arrayValue)
		{
            hotKeyConf.resize(hotkeyConfJson.size());
			std::list<HotKeyConf>::iterator iter = hotKeyConf.begin();

			for (int i=0; i<hotkeyConfJson.size(); i++)
			{
				const Json::Value &hotkeyJson = hotkeyConfJson[i];
				class HotKeyConf &cfg = *iter++;
				if (hotkeyJson.type() == Json::objectValue)
				{
					cfg.keyCode = hotkeyJson.get("keyCode", cfg.keyCode.c_str()).asString().c_str();
					int id = vkey_find(cfg.keyCode.c_str());
					if (id >= 0)
					{
						cfg.vkCode = vkey_list[id].vkey;
					}
					else
					{
						cfg.vkCode = -1;
					}
					cfg.modifiers = hotkeyJson.get("modifiers", cfg.modifiers).asInt();
					cfg.global = hotkeyJson.get("global", cfg.global).asBool();
					const Json::Value &action = hotkeyJson["action"];
					cfg.action.type = static_cast<Action::Type>(action.get("type", cfg.action.type).asInt());
					cfg.action.id = action.get("id", cfg.action.id).asInt();
					action.getAString("scriptFile", cfg.action.scriptFile);
				}
			}
		}
	}

	{
		const Json::Value &phoneConfJson = root["phoneConf"];
		if (phoneConfJson.type() == Json::arrayValue)
		{
			phoneConf.resize(phoneConfJson.size());
			std::list<PhoneConf>::iterator iter = phoneConf.begin();
			for (int i=0; i<phoneConfJson.size(); i++)
			{
				const Json::Value &phoneJson = phoneConfJson[i];
				PhoneConf &cfg = *iter++;
				cfg.dllName = phoneJson.get("dllName", cfg.dllName.c_str()).asString().c_str();
			}
		}
	}

	{
		const Json::Value &offeredJson = root["phoneAutoloadOffered"];
		if (offeredJson.type() == Json::arrayValue)
		{
			phoneAutoloadOffered.clear();
			for (unsigned int i=0; i<offeredJson.size(); i++)
			{
				if (offeredJson[i].isString())
					phoneAutoloadOffered.push_back(offeredJson[i].asString());
			}
		}
	}

	{
		const Json::Value &guiJson = root["gui"];
		int scalingPct = guiJson.get("scalingPct", gui.scalingPct).asInt();
		if (scalingPct >= gui.SCALING_MIN && scalingPct < gui.SCALING_MAX) {
			gui.scalingPct = scalingPct;
		}
	}

	{
		const Json::Value &frmMainJson = root["frmMain"];
		int iWidth = frmMainJson.get("AppCollapsedWidth", frmMain.collapsedWidth).asInt();
		if (iWidth >= _frmMain::MIN_WIDTH)
		{
			frmMain.collapsedWidth = iWidth;
		}
		iWidth = frmMainJson.get("AppExpandedWidth", frmMain.expandedWidth).asInt();
		if (iWidth >= _frmMain::MIN_WIDTH)
		{
			frmMain.expandedWidth = iWidth;
		}
		int iHeight = frmMainJson.get("AppCollapsedHeight", frmMain.collapsedHeight).asInt();
		if (iHeight >= _frmMain::MIN_HEIGHT)
		{
			frmMain.collapsedHeight = iHeight;
		}
		iHeight = frmMainJson.get("AppExpandedHeight", frmMain.expandedHeight).asInt();
		if (iHeight >= _frmMain::MIN_HEIGHT)
		{
			frmMain.expandedHeight = iHeight;
		}
		frmMainJson.getInt("ExpandingPosLeftOffset", frmMain.expandingPosLeftOffset);
		frmMainJson.getInt("ExpandingPosTopOffset", frmMain.expandingPosTopOffset);

		frmMainJson.getInt("CallPanelCollapsedLeft", frmMain.collapsedCallPanelLeft);
		frmMainJson.getInt("CallPanelCollapsedTop", frmMain.collapsedCallPanelTop);
		frmMainJson.getInt("CallPanelExpandedLeft", frmMain.expandedCallPanelLeft);
		frmMainJson.getInt("CallPanelExpandedTop", frmMain.expandedCallPanelTop);
		frmMainJson.getInt("CallPanelHeight", frmMain.callPanelHeight);

		frmMainJson.getInt("MainPanelCollapsedLeft", frmMain.collapsedMainPanelLeft);
		frmMainJson.getInt("MainPanelCollapsedTop", frmMain.collapsedMainPanelTop);
		frmMainJson.getInt("MainPanelExpandedLeft", frmMain.expandedMainPanelLeft);
		frmMainJson.getInt("MainPanelExpandedTop", frmMain.expandedMainPanelTop);
		frmMainJson.getInt("MainPanelHeight", frmMain.mainPanelHeight);

		frmMain.bSpeedDialVisible = frmMainJson.get("SpeedDialVisible", frmMain.bSpeedDialVisible).asBool();

		frmMainJson.getBool("UseClientAreaSizes", frmMain.bUseClientAreaSizes);

		frmMainJson.getInt("AppPositionX", frmMain.iPosX);
		frmMainJson.getInt("AppPositionY", frmMain.iPosY);
		
		frmMain.bWindowMaximized = frmMainJson.get("Maximized", frmMain.bWindowMaximized).asBool();
		frmMain.bAlwaysOnTop = frmMainJson.get("AlwaysOnTop", frmMain.bAlwaysOnTop).asBool();
		frmMainJson.getBool("KeepForeground", frmMain.bKeepForeground);
		frmMainJson.getBool("HideCallPanel", frmMain.bHideCallPanel);
		frmMainJson.getBool("HideMakeCallButton", frmMain.bHideMakeCallButton);
		frmMainJson.getBool("HideHangupButton", frmMain.bHideHangupButton);
		frmMainJson.getBool("HideMainPanel", frmMain.bHideMainPanel);
		frmMain.bSpeedDialPopupMenu = frmMainJson.get("SpeedDialPopupMenu", frmMain.bSpeedDialPopupMenu).asBool();
		frmMain.bSpeedDialIgnorePresenceNote = frmMainJson.get("SpeedDialIgnorePresenceNote", frmMain.bSpeedDialIgnorePresenceNote).asBool();
		frmMain.bSpeedDialIgnoreDialogInfoRemoteIdentity = frmMainJson.get("SpeedDialIgnoreDialogInfoRemoteIdentity", frmMain.bSpeedDialIgnoreDialogInfoRemoteIdentity).asBool();
		frmMain.bSpeedDialKeepPreviousDialogInfoRemoteIdentityIfMissing = frmMainJson.get("SpeedDialKeepPreviousDialogInfoRemoteIdentityIfMissing", frmMain.bSpeedDialKeepPreviousDialogInfoRemoteIdentityIfMissing).asBool();
		frmMain.bSpeedDialIgnoreOrClearDialogInfoRemoteIdentityIfTerminated = frmMainJson.get("SpeedDialIgnoreOrClearDialogInfoRemoteIdentityIfTerminated", frmMain.bSpeedDialIgnoreOrClearDialogInfoRemoteIdentityIfTerminated).asBool();

		{
			int tmp = frmMain.dialogInfoPreferredState;;
			frmMainJson.getInt("DialogInfoPreferredState", tmp);
			if (tmp >= 0 && tmp < _frmMain::DIALOG_INFO_PREFERRED__LIMITER)
			{
				frmMain.dialogInfoPreferredState = static_cast<enum _frmMain::DialogInfoPreferredState>(tmp);
			}
		}

		{
			// dealing with transition to version 0.2.00.00 - new console configuration
			SettingsAppVersion ver0p2;
			ver0p2.FileVersionMS = 2;
			ver0p2.FileVersionLS = 0;

			if (info.appVersion < ver0p2)
			{
				// speed dial column width(s)
				// translating column count + column widths into application width in expanded state
				// - changed from single int to array in 0.1.66.2
				// - removed in 0.2.00.0
				int iSpeedDialSize = frmMainJson.get("SpeedDialSize", 2).asInt();
				if (iSpeedDialSize >= 0 && iSpeedDialSize <= 11)
				{
                    iSpeedDialSize += 1;
					enum {
						MIN_SPEED_DIAL_COL_WIDTH = 40
					};
					enum {
						MAX_SPEED_DIAL_COL_WIDTH = 400
					};

					const Json::Value &jvs = frmMainJson["SpeedDialWidth"];
					if (jvs.type() == Json::intValue || jvs.type() == Json::uintValue)
					{
						int iSpeedDialWidth = jvs.asUInt();
						if (iSpeedDialSize == 1 && iSpeedDialWidth >= MIN_SPEED_DIAL_COL_WIDTH && iSpeedDialWidth <= MAX_SPEED_DIAL_COL_WIDTH)
						{
							frmMain.expandedWidth = Sizes::FIRST_COLUMN_LEFT + iSpeedDialWidth + 2;
							frmMain.pre0p2speedDialWidth.resize(iSpeedDialSize);
							frmMain.pre0p2speedDialWidth[0] = iSpeedDialWidth;
						}
					}
					else if (jvs.type() == Json::arrayValue)
					{
						if (jvs.size() >= iSpeedDialSize)
						{
							frmMain.pre0p2speedDialWidth.resize(iSpeedDialSize);
                            frmMain.expandedWidth = Sizes::FIRST_COLUMN_LEFT;
							for (unsigned int i=0; i<iSpeedDialSize; i++)
							{
								int iSpeedDialWidth = jvs[i].asInt();
								if (iSpeedDialWidth >= MIN_SPEED_DIAL_COL_WIDTH && iSpeedDialWidth <= MAX_SPEED_DIAL_COL_WIDTH)
								{
									frmMain.pre0p2speedDialWidth[i] = iSpeedDialWidth;
								}
								else
								{
									frmMain.pre0p2speedDialWidth[i] = Sizes::COLUMN_WIDTH;
								}
								frmMain.expandedWidth += frmMain.pre0p2speedDialWidth[i] + Sizes::COLUMN_SEPARATION;
							}
							frmMain.expandedWidth += Sizes::COLUMN_SEPARATION;
						}
					}
				}

				bool bSpeedDialOnly = frmMainJson.get("SpeedDialOnly", false).asBool();
				if (bSpeedDialOnly)
				{
					frmMain.bHideCallPanel = true;
					frmMain.bHideMainPanel = true;
				}
			}
		}

		frmMain.bStartMinimizedToTray = frmMainJson.get("StartMinimizedToTray", frmMain.bStartMinimizedToTray).asBool();
		frmMainJson.getBool("Autostart", frmMain.bAutostart);
		frmMain.bXBtnMinimize = frmMainJson.get("XBtnMinimize", frmMain.bXBtnMinimize).asBool();
		frmMain.bRestoreOnIncomingCall = frmMainJson.get("RestoreOnIncomingCall", frmMain.bRestoreOnIncomingCall).asBool();
		frmMain.bSingleInstance = frmMainJson.get("SingleInstance", frmMain.bSingleInstance).asBool();
		frmMain.mainIcon = frmMainJson.get("MainIcon", frmMain.mainIcon.c_str()).asString().c_str();
		frmMain.trayNotificationImage = frmMainJson.get("TrayNotificationImage", frmMain.trayNotificationImage.c_str()).asString().c_str();

		frmMain.bNoBeepOnEnterKey = frmMainJson.get("NoBeepOnEnterKey", frmMain.bNoBeepOnEnterKey).asBool();
		frmMain.bHideSettings = frmMainJson.get("HideSettings", frmMain.bHideSettings).asBool();
		frmMain.bHideView = frmMainJson.get("HideView", frmMain.bHideView).asBool();
		frmMain.bHideTools = frmMainJson.get("HideTools", frmMain.bHideTools).asBool();
		frmMain.bHideHelp = frmMainJson.get("HideHelp", frmMain.bHideHelp).asBool();
		frmMain.bKioskMode = frmMainJson.get("KioskMode", frmMain.bKioskMode).asBool();
		frmMain.bHideStatusBar = frmMainJson.get("HideStatusBar", frmMain.bHideStatusBar).asBool();
		frmMain.bHideMainMenu = frmMainJson.get("HideMainMenu", frmMain.bHideMainMenu).asBool();
		frmMainJson.getBool("HideDialpad", frmMain.bHideDialpad);
		frmMainJson.getBool("Borderless", frmMain.bBorderless);

		frmMain.bHideSpeedDialToggleButton = frmMainJson.get("HideSpeedDialToggleButton", frmMain.bHideSpeedDialToggleButton).asBool();
		frmMain.bHideMouseCursor = frmMainJson.get("HideMouseCursor", frmMain.bHideMouseCursor).asBool();
		frmMain.bShowWhenAnsweringCall = frmMainJson.get("ShowWhenAnsweringCall", frmMain.bShowWhenAnsweringCall).asBool();
		frmMain.bShowWhenMakingCall = frmMainJson.get("ShowWhenMakingCall", frmMain.bShowWhenMakingCall).asBool();
		frmMain.bUseCustomApplicationTitle = frmMainJson.get("UseCustomApplicationTitle", frmMain.bUseCustomApplicationTitle).asBool();
		frmMain.customApplicationTitle = frmMainJson.get("CustomApplicationTitle", frmMain.customApplicationTitle.c_str()).asString().c_str();
		frmMain.bUseCustomCaption = frmMainJson.get("UseCustomCaption", frmMain.bUseCustomCaption).asBool();
		frmMain.customCaption = frmMainJson.get("CustomCaption", frmMain.customCaption.c_str()).asString().c_str();
		frmMain.bShowSettingsIfAccountSettingIsHidden = frmMainJson.get("ShowSettingsIfAccountSettingIsHidden", frmMain.bShowSettingsIfAccountSettingIsHidden).asBool();
		frmMainJson.getBool("NoTaskbarButtonRestore", frmMain.bNoTaskbarButtonRestore);
		frmMainJson.getBool("NoTrayIcon", frmMain.bNoTrayIcon);
		{
			int tmp = frmMainJson.get("Layout", frmMain.layout).asInt();
			if (tmp >= 0 && tmp < _frmMain::Layout_Limiter)
			{
            	frmMain.layout = static_cast<_frmMain::Layout>(tmp);
			}
		}
		{
			int tmp = frmMainJson.get("DialComboboxOrder", frmMain.dialComboboxOrder).asInt();
			if (tmp >= 0 && tmp < _frmMain::DialComboboxOrder_Limiter)
			{
            	frmMain.dialComboboxOrder = static_cast<_frmMain::DialComboboxOrder>(tmp);
			}
		}
		{
			const Json::Value &bitmapsJson = frmMainJson["bitmaps"];
			struct _frmMain::_bitmaps &bitmaps = frmMain.bitmaps;
			bitmapsJson.getAString("bmpBtnResetMicVolume", bitmaps.bmpBtnResetMicVolume);
			bitmapsJson.getAString("bmpBtnResetSpeakerVolume", bitmaps.bmpBtnResetSpeakerVolume);
			bitmapsJson.getAString("bmpBtnBackspace", bitmaps.bmpBtnBackspace);
			bitmapsJson.getAString("bmpConsoleHide", bitmaps.bmpConsoleHide);
			bitmapsJson.getAString("bmpConsoleShow", bitmaps.bmpConsoleShow);
		}
	}

	trayNotifier.fromJson(root["frmTrayNotifier"]);

	{
		const Json::Value &frmContactPopupJson = root["frmContactPopup"];
		frmContactPopup.showOnIncoming = frmContactPopupJson.get("ShowOnIncoming", frmContactPopup.showOnIncoming).asBool();
		frmContactPopup.showOnOutgoing = frmContactPopupJson.get("ShowOnOutgoing", frmContactPopup.showOnOutgoing).asBool();
		frmContactPopup.iPosX = frmContactPopupJson.get("PosX", frmContactPopup.iPosX).asInt();
		frmContactPopup.iPosY = frmContactPopupJson.get("PosY", frmContactPopup.iPosY).asInt();
		frmContactPopup.iWidth = frmContactPopupJson.get("Width", frmContactPopup.iWidth).asInt();
		frmContactPopup.iHeight = frmContactPopupJson.get("Height", frmContactPopup.iHeight).asInt();
	}

	const Json::Value &frmSpeedDialJson = root["frmSpeedDial"];
	frmSpeedDial.useGrid = frmSpeedDialJson.get("UseGrid", frmSpeedDial.useGrid).asBool();
	frmSpeedDial.gridSize = frmSpeedDialJson.get("GridSize", frmSpeedDial.gridSize).asInt();
	if (frmSpeedDial.gridSize < _frmSpeedDial::MIN_GRID_SIZE || frmSpeedDial.gridSize > _frmSpeedDial::MAX_GRID_SIZE)
		frmSpeedDial.gridSize = _frmSpeedDial::DEFAULT_GRID_SIZE;
	frmSpeedDial.showStatus = frmSpeedDialJson.get("ShowStatus", frmSpeedDial.showStatus).asBool();
	frmSpeedDial.hideEmptyStatus = frmSpeedDialJson.get("HideEmptyStatus", frmSpeedDial.hideEmptyStatus).asBool();
	frmSpeedDialJson.getBool("DragApplicationWithButtonContainer", frmSpeedDial.dragApplicationWithButtonContainer);
	frmSpeedDialJson.getBool("SaveAllSettings", frmSpeedDial.saveAllSettings);
	frmSpeedDial.statusPanelHeight = frmSpeedDialJson.get("StatusPanelHeight", frmSpeedDial.statusPanelHeight).asInt();
	if (frmSpeedDial.statusPanelHeight < _frmSpeedDial::MIN_STATUS_PANEL_HEIGHT || frmSpeedDial.statusPanelHeight > _frmSpeedDial::MAX_STATUS_PANEL_HEIGHT)
		frmSpeedDial.statusPanelHeight = _frmSpeedDial::DEF_STATUS_PANEL_HEIGHT;

	logging.fromJson(root["Logging"]);

	{
		const Json::Value &CallsJson = root["Calls"];
		CallsJson.getAString("ExtraHeaderLines", Calls.extraHeaderLines);
		CallsJson.getBool("DisconnectCallOnAudioError", Calls.bDisconnectCallOnAudioError);
		// earlier versions: single setting for device error and end of file
		Calls.bDisconnectCallOnAudioFileEnd = Calls.bDisconnectCallOnAudioError;
		CallsJson.getBool("DisconnectCallOnAudioFileEnd", Calls.bDisconnectCallOnAudioFileEnd);
		CallsJson.getBool("EnableAutoAnswerEvenIfAnotherCallIsActive", Calls.enableAutoAnswerEvenIfAnotherCallIsActive);
		CallsJson.getBool("AutoHoldWhenSwitchingCalls", Calls.autoHoldWhenSwitchingCalls);
		CallsJson.getBool("AutoSwitchToCallAnsweredFromTray", Calls.autoSwitchToCallAnsweredFromTray);

		{
			const Json::Value &jaa = CallsJson["autoAnswerSecondCall"];
			struct _Calls::AutoAnswerSecondCall &aa = Calls.autoAnswerSecondCall;
			jaa.getBool("enabled", aa.enabled);
			jaa.getInt("code", aa.code);
			jaa.getAString("reason", aa.reason);
		}
	}

	{
		const Json::Value &DisplayJson = root["Display"];
		Display.bUserOnlyClip = DisplayJson.get("UserOnlyClip", Display.bUserOnlyClip).asBool();
		Display.bDecodeUtfDisplayToAnsi = DisplayJson.get("DecodeUtfDisplayToAnsi", Display.bDecodeUtfDisplayToAnsi).asBool();
		Display.bUsePAssertedIdentity = DisplayJson.get("UsePAssertedIdentity", Display.bUsePAssertedIdentity).asBool();
    }

	{
		const Json::Value &IntegrationJson = root["Integration"];
		Integration.bAddFilterWMCopyData = IntegrationJson.get("AddFilterWMCopyData", Integration.bAddFilterWMCopyData).asBool();
		Integration.asProtocol = IntegrationJson.get("Protocol", Integration.asProtocol.c_str()).asString().c_str();
		Integration.bDoNotUseSipPrefixForDirectIpCalls = IntegrationJson.get("DoNotUseSipPrefixForDirectIpCalls", Integration.bDoNotUseSipPrefixForDirectIpCalls).asBool();
		IntegrationJson.getBool("DoNotPassParametersToPreviousInstance", Integration.bDoNotPassParametersToPreviousInstance);
		IntegrationJson.getBool("AcceptCommandLineScript", Integration.bAcceptCommandLineScript);
    }

	{
		const Json::Value &RingJson = root["Ring"];
		Ring.defaultRing = RingJson.get("DefaultRing", Ring.defaultRing.c_str()).asString().c_str();
		const Json::Value &bellcore = RingJson["Bellcore"];
		for (int i=0; i<std::min(sizeof(Ring.bellcore)/sizeof(Ring.bellcore[0]), bellcore.size()); i++)
		{
			if (!bellcore[i].asString().empty())
			{
				Ring.bellcore[i] = bellcore[i].asString().c_str();
			}
		}
	}

	{
		const Json::Value &HttpQueryJson = root["HttpQuery"];
		HttpQuery.url = HttpQueryJson.get("Url", HttpQuery.url.c_str()).asString().c_str();
		_HttpQuery::OpenMode openMode = static_cast<_HttpQuery::OpenMode>(HttpQueryJson.get("OpenMode", HttpQuery.openMode).asInt());
		if (openMode >= 0 && openMode < _HttpQuery::openModeLimiter)
		{
			HttpQuery.openMode = openMode;
		}
	}

	{
		const Json::Value &SipAccessUrlJson = root["SipAccessUrl"];
		_SipAccessUrl::AccessMode accessMode = static_cast<_SipAccessUrl::AccessMode>(SipAccessUrlJson.get("AccessMode", SipAccessUrl.accessMode).asInt());
		if (accessMode >= 0 && accessMode < _SipAccessUrl::accessModeLimiter)
		{
			SipAccessUrl.accessMode = accessMode;
		}
	}

	{
		const Json::Value &jv = root["Contacts"];
		jv.getAString("File", Contacts.file);
		jv.getBool("CheckIfFileUpdated", Contacts.checkIfFileUpdated);
		jv.getUInt("CheckIfFileUpdatedPeriod", Contacts.checkIfFileUpdatedPeriod);
		Contacts.filterUsingNote = jv.get("FilterUsingNote", Contacts.filterUsingNote).asBool();
		Contacts.fuzzyNumberMatch = jv.get("FuzzyNumberMatch", Contacts.fuzzyNumberMatch).asBool();
		jv.getBool("OpenFileOnIncoming", Contacts.openFileOnIncoming);
		jv.getBool("OpenFileOnOutgoing", Contacts.openFileOnOutgoing);
		jv.getBool("StoreNoteInSeparateFile", Contacts.storeNoteInSeparateFile);
	}

	history.fromJson(root["History"]);

	{
		const Json::Value &MessagesJson = root["Messages"];
		MessagesJson.getAString("Ring", Messages.ring);
	}

	{
		const Json::Value &ScriptsJson = root["Scripts"];
		Scripts.onMakeCall = ScriptsJson.get("OnMakeCall", Scripts.onMakeCall.c_str()).asString().c_str();
		Scripts.onCallState = ScriptsJson.get("OnCallState", Scripts.onCallState.c_str()).asString().c_str();
		Scripts.onStreamingState = ScriptsJson.get("OnStreamingState", Scripts.onStreamingState.c_str()).asString().c_str();
		Scripts.onRegistrationState = ScriptsJson.get("OnRegistrationState", Scripts.onRegistrationState.c_str()).asString().c_str();
		ScriptsJson.getAString("OnRecorderState", Scripts.onRecorderState);
		ScriptsJson.getAString("OnEncryptionState", Scripts.onEncryptionState);
		Scripts.onStartup = ScriptsJson.get("OnStartup", Scripts.onStartup.c_str()).asString().c_str();
		Scripts.onTimer = ScriptsJson.get("OnTimer", Scripts.onTimer.c_str()).asString().c_str();
		int timer = ScriptsJson.get("Timer", Scripts.timer).asInt();
		if (timer > 0)
			Scripts.timer = timer;
		ScriptsJson.getAString("OnTimer2", Scripts.onTimer2);
		int timer2 = ScriptsJson.get("Timer2", Scripts.timer2).asInt();
		if (timer2 > 0)
			Scripts.timer2 = timer2;
		Scripts.onDialogInfo = ScriptsJson.get("OnDialogInfo", Scripts.onDialogInfo.c_str()).asString().c_str();
		Scripts.onDial = ScriptsJson.get("OnDial", Scripts.onDial.c_str()).asString().c_str();
		Scripts.onProgrammableButton = ScriptsJson.get("OnProgrammableButton", Scripts.onProgrammableButton.c_str()).asString().c_str();
		ScriptsJson.getAString("OnProgrammableButtonMouseUpDown", Scripts.onProgrammableButtonMouseUpDown);
		Scripts.onAudioDeviceError = ScriptsJson.get("OnAudioDeviceError", Scripts.onAudioDeviceError.c_str()).asString().c_str();
		ScriptsJson.getAString("OnCustomRequestReply", Scripts.onCustomRequestReply);
		ScriptsJson.getAString("OnContactNoteOpen", Scripts.onContactNoteOpen);
		ScriptsJson.getAString("OnSimpleMessageRx", Scripts.onSimpleMessageRx);
	}

	{
		const Json::Value &jScriptWindow = root["ScriptWindow"];
		{
            ScriptWindow.lastDir = jScriptWindow.get("LastDir", ScriptWindow.lastDir.c_str()).asCString();
			const Json::Value &jMRU = jScriptWindow["MRU"];
			if (jMRU.type() == Json::arrayValue)
			{
				// it's highly unlikely that MRU would need merging old configuration with new one,
				// but old values are still used for consistency
				unsigned int count = std::min<unsigned>(jMRU.size(), _ScriptWindow::MRU_LIMIT);
				ScriptWindow.MRU.resize(count);
				for (unsigned int i=0; i<count; i++)
				{
					if (jMRU[i].type() == Json::stringValue)
					{
						ScriptWindow.MRU[i] = jMRU.get(i, ScriptWindow.MRU[i].c_str()).asString().c_str();
					}
				}
			}
		}
	}

	{
		const Json::Value &jv = root["Translation"];
		jv.getAString("language", Translation.language);
		jv.getBool("logMissingKeys", Translation.logMissingKeys);
	}

	{
		const Json::Value &jv = root["buttonContainers"];
		if (jv.type() == Json::arrayValue)
		{
			for (unsigned int i=0; i<jv.size(); i++)
			{
				if (i >= buttonContainers.size())
					break;
				buttonContainers[i].FromJson(jv[i]);
			}
		}
	}

	dialpad.fromJson(root["dialpad"]);

	{
		// dealing with transition to version 0.2.14 when proper scaling for dialpad elements was added
		// assuming that user fixed it in previos version manually and settings in file
		// have to be scaled back to keep user settings
		SettingsAppVersion verNew;
		verNew.FileVersionMS = 2;
		verNew.FileVersionLS = 14;
		if (info.appVersion < verNew)
		{
			float scale = static_cast<float>(appSettings.gui.scalingPct) / 100.0f;
			for (unsigned int i=0; i<sizeof(dialpad.elements)/sizeof(dialpad.elements[0]); i++)
			{
				DialpadConf::ElementConf &el = appSettings.dialpad.elements[i];
				el.left /= scale;
				el.top /= scale;
				el.width /= scale;
				el.height /= scale;
			}
		}
	}

	video.fromJson(root["video"]);

	{
		const Json::Value &jv = root["branding"];
		jv.getAString("appUrl", branding.appUrl);
	}

	{
		const Json::Value &jLocking = root["locking"];
		if (jLocking.type() == Json::objectValue)
		{
			const Json::Value &jhsp = jLocking["hiddenSettingsPages"];
			if (jhsp.type() == Json::arrayValue)
			{
				locking.hiddenSettingsPages.clear();
				for (unsigned int i=0; i<jhsp.size(); i++)
				{
					AnsiString name = jhsp[i].asAString();
					locking.hiddenSettingsPages.push_back(name);
				}
			}
		}
	}
}

Json::Value Settings::ToJson(void)
{
	Json::Value root;

	{
		// update application version in settings
		info.appVersion.FromAppExe();
		info.appVersion.ToJson(root["info"]);
	}

	root["gui"]["scalingPct"] = gui.scalingPct;

	{
		Json::Value& jv = root["frmMain"];
		jv["AppCollapsedWidth"] = frmMain.collapsedWidth;
		jv["AppCollapsedHeight"] = frmMain.collapsedHeight;
		jv["AppExpandedWidth"] = frmMain.expandedWidth;
		jv["AppExpandedHeight"] = frmMain.expandedHeight;
		jv["AppPositionX"] = frmMain.iPosX;
		jv["AppPositionY"] = frmMain.iPosY;
		jv["ExpandingPosLeftOffset"] = frmMain.expandingPosLeftOffset;
		jv["ExpandingPosTopOffset"] = frmMain.expandingPosTopOffset;

		jv["CallPanelCollapsedLeft"] = frmMain.collapsedCallPanelLeft;
		jv["CallPanelCollapsedTop"] = frmMain.collapsedCallPanelTop;
		jv["CallPanelExpandedLeft"] = frmMain.expandedCallPanelLeft;
		jv["CallPanelExpandedTop"] = frmMain.expandedCallPanelTop;
		jv["CallPanelHeight"] = frmMain.callPanelHeight;

		jv["MainPanelCollapsedLeft"] = frmMain.collapsedMainPanelLeft;
		jv["MainPanelCollapsedTop"] = frmMain.collapsedMainPanelTop;
		jv["MainPanelExpandedLeft"] = frmMain.expandedMainPanelLeft;
		jv["MainPanelExpandedTop"] = frmMain.expandedMainPanelTop;
		jv["MainPanelHeight"] = frmMain.mainPanelHeight;

		jv["Maximized"] = frmMain.bWindowMaximized;
		jv["AlwaysOnTop"] = frmMain.bAlwaysOnTop;
		jv["KeepForeground"] = frmMain.bKeepForeground;
		jv["SpeedDialVisible"] = frmMain.bSpeedDialVisible;
		jv["UseClientAreaSizes"] = frmMain.bUseClientAreaSizes;
		jv["HideCallPanel"] = frmMain.bHideCallPanel;
		jv["HideMakeCallButton"] = frmMain.bHideMakeCallButton;
		jv["HideHangupButton"] = frmMain.bHideHangupButton;
		jv["HideMainPanel"] = frmMain.bHideMainPanel;
		jv["SpeedDialPopupMenu"] = frmMain.bSpeedDialPopupMenu;
		jv["SpeedDialIgnorePresenceNote"] = frmMain.bSpeedDialIgnorePresenceNote;
		jv["SpeedDialIgnoreDialogInfoRemoteIdentity"] = frmMain.bSpeedDialIgnoreDialogInfoRemoteIdentity;
		jv["SpeedDialKeepPreviousDialogInfoRemoteIdentityIfMissing"] = frmMain.bSpeedDialKeepPreviousDialogInfoRemoteIdentityIfMissing;
		jv["SpeedDialIgnoreOrClearDialogInfoRemoteIdentityIfTerminated"] = frmMain.bSpeedDialIgnoreOrClearDialogInfoRemoteIdentityIfTerminated;
		jv["DialogInfoPreferredState"] = frmMain.dialogInfoPreferredState;
		jv["StartMinimizedToTray"] = frmMain.bStartMinimizedToTray;
		jv["Autostart"] = frmMain.bAutostart;
		jv["XBtnMinimize"] = frmMain.bXBtnMinimize;
		jv["RestoreOnIncomingCall"] = frmMain.bRestoreOnIncomingCall;
		jv["SingleInstance"] = frmMain.bSingleInstance;
		jv["MainIcon"] = frmMain.mainIcon.c_str();
		jv["TrayNotificationImage"] = frmMain.trayNotificationImage.c_str();
		jv["NoBeepOnEnterKey"] = frmMain.bNoBeepOnEnterKey;
		jv["HideSettings"] = frmMain.bHideSettings;
		jv["HideView"] = frmMain.bHideView;
		jv["HideTools"] = frmMain.bHideTools;
		jv["HideHelp"] = frmMain.bHideHelp;
		jv["KioskMode"] = frmMain.bKioskMode;
		jv["HideStatusBar"] = frmMain.bHideStatusBar;
		jv["HideMainMenu"] = frmMain.bHideMainMenu;
		jv["HideDialpad"] = frmMain.bHideDialpad;
		jv["Borderless"] = frmMain.bBorderless;

		jv["HideSpeedDialToggleButton"] = frmMain.bHideSpeedDialToggleButton;
		jv["HideMouseCursor"] = frmMain.bHideMouseCursor;
		jv["ShowWhenAnsweringCall"] = frmMain.bShowWhenAnsweringCall;
		jv["ShowWhenMakingCall"] = frmMain.bShowWhenMakingCall;
		jv["UseCustomApplicationTitle"] = frmMain.bUseCustomApplicationTitle;
		jv["CustomApplicationTitle"] = frmMain.customApplicationTitle.c_str();
		jv["UseCustomCaption"] = frmMain.bUseCustomCaption;
		jv["CustomCaption"] = frmMain.customCaption.c_str();
		jv["ShowSettingsIfAccountSettingIsHidden"] = frmMain.bShowSettingsIfAccountSettingIsHidden;
		jv["NoTaskbarButtonRestore"] = frmMain.bNoTaskbarButtonRestore;
		jv["NoTrayIcon"] = frmMain.bNoTrayIcon;
		jv["Layout"] = frmMain.layout;
		jv["DialComboboxOrder"] = frmMain.dialComboboxOrder;

		{
			Json::Value &bitmapsJson = jv["bitmaps"];
			const struct _frmMain::_bitmaps &bitmaps = frmMain.bitmaps;
			bitmapsJson["bmpBtnResetMicVolume"] = bitmaps.bmpBtnResetMicVolume;
			bitmapsJson["bmpBtnResetSpeakerVolume"] = bitmaps.bmpBtnResetSpeakerVolume;
			bitmapsJson["bmpBtnBackspace"] = bitmaps.bmpBtnBackspace;
			bitmapsJson["bmpConsoleHide"] = bitmaps.bmpConsoleHide;
			bitmapsJson["bmpConsoleShow"] = bitmaps.bmpConsoleShow;
		}
	}

	trayNotifier.toJson(root["frmTrayNotifier"]);

	root["frmContactPopup"]["ShowOnIncoming"] = frmContactPopup.showOnIncoming;
	root["frmContactPopup"]["ShowOnOutgoing"] = frmContactPopup.showOnOutgoing;
	root["frmContactPopup"]["PosX"] = frmContactPopup.iPosX;
	root["frmContactPopup"]["PosY"] = frmContactPopup.iPosY;
	root["frmContactPopup"]["Width"] = frmContactPopup.iWidth;
	root["frmContactPopup"]["Height"] = frmContactPopup.iHeight;

	{
		Json::Value &jv = root["frmSpeedDial"];
		jv["UseGrid"] = frmSpeedDial.useGrid;
		jv["GridSize"] = frmSpeedDial.gridSize;
		jv["ShowStatus"] = frmSpeedDial.showStatus;
		jv["HideEmptyStatus"] = frmSpeedDial.hideEmptyStatus;
		jv["DragApplicationWithButtonContainer"] = frmSpeedDial.dragApplicationWithButtonContainer;
		jv["SaveAllSettings"] = frmSpeedDial.saveAllSettings;
		jv["StatusPanelHeight"] = frmSpeedDial.statusPanelHeight;
	}
	
	logging.toJson(root["Logging"]);

	{
		Json::Value &jv = root["Calls"];
		jv["ExtraHeaderLines"] = Calls.extraHeaderLines.c_str();
		jv["DisconnectCallOnAudioError"] = Calls.bDisconnectCallOnAudioError;
		jv["DisconnectCallOnAudioFileEnd"] = Calls.bDisconnectCallOnAudioFileEnd;
		jv["EnableAutoAnswerEvenIfAnotherCallIsActive"] = Calls.enableAutoAnswerEvenIfAnotherCallIsActive;
		jv["AutoHoldWhenSwitchingCalls"] = Calls.autoHoldWhenSwitchingCalls;
		jv["AutoSwitchToCallAnsweredFromTray"] = Calls.autoSwitchToCallAnsweredFromTray;
		{
			Json::Value &jaa = jv["autoAnswerSecondCall"];
			const struct _Calls::AutoAnswerSecondCall &aa = Calls.autoAnswerSecondCall;
			jaa["enabled"] = aa.enabled;
			jaa["code"] = aa.code;
			jaa["reason"] = aa.reason;
		}
	}


	root["Display"]["UserOnlyClip"] = Display.bUserOnlyClip;
	root["Display"]["DecodeUtfDisplayToAnsi"] = Display.bDecodeUtfDisplayToAnsi;
	root["Display"]["UsePAssertedIdentity"] = Display.bUsePAssertedIdentity;

	{
		Json::Value &jIntegration = root["Integration"];
		jIntegration["AddFilterWMCopyData"] = Integration.bAddFilterWMCopyData;
		jIntegration["Protocol"] = Integration.asProtocol.c_str();
		jIntegration["DoNotUseSipPrefixForDirectIpCalls"] = Integration.bDoNotUseSipPrefixForDirectIpCalls;
		jIntegration["DoNotPassParametersToPreviousInstance"] = Integration.bDoNotPassParametersToPreviousInstance;
		jIntegration["AcceptCommandLineScript"] = Integration.bAcceptCommandLineScript;
	}

	root["Ring"]["DefaultRing"] = Ring.defaultRing.c_str();
	for (int i=0; i<sizeof(Ring.bellcore)/sizeof(Ring.bellcore[0]); i++)
	{
		root["Ring"]["Bellcore"][i] = Ring.bellcore[i].c_str();
	}

	root["HttpQuery"]["Url"] = HttpQuery.url.c_str();
	root["HttpQuery"]["OpenMode"] = HttpQuery.openMode;

	root["SipAccessUrl"]["AccessMode"] = SipAccessUrl.accessMode;

	{
		Json::Value &jv = root["Contacts"];
		jv["File"] = Contacts.file;
		jv["CheckIfFileUpdated"] = Contacts.checkIfFileUpdated;
		jv["CheckIfFileUpdatedPeriod"] = Contacts.checkIfFileUpdatedPeriod;
		jv["FilterUsingNote"] = Contacts.filterUsingNote;
		jv["FuzzyNumberMatch"] = Contacts.fuzzyNumberMatch;
		jv["OpenFileOnIncoming"] = Contacts.openFileOnIncoming;
		jv["OpenFileOnOutgoing"] = Contacts.openFileOnOutgoing;
		jv["StoreNoteInSeparateFile"] = Contacts.storeNoteInSeparateFile;
	}

	history.toJson(root["History"]);

	{
		Json::Value &MessagesJson = root["Messages"];
		MessagesJson["Ring"] = Messages.ring;
	}

	{
		Json::Value &jv = root["Scripts"];
		jv["OnMakeCall"] = Scripts.onMakeCall.c_str();
		jv["OnCallState"] = Scripts.onCallState.c_str();
		jv["OnStreamingState"] = Scripts.onStreamingState.c_str();
		jv["OnRegistrationState"] = Scripts.onRegistrationState.c_str();
		jv["OnRecorderState"] = Scripts.onRecorderState;
		jv["OnEncryptionState"] = Scripts.onEncryptionState;
		jv["OnStartup"] = Scripts.onStartup.c_str();
		jv["OnTimer"] = Scripts.onTimer.c_str();
		jv["Timer"] = Scripts.timer;
		jv["OnTimer2"] = Scripts.onTimer2;
		jv["Timer2"] = Scripts.timer2;
		jv["OnDialogInfo"] = Scripts.onDialogInfo.c_str();
		jv["OnDial"] = Scripts.onDial.c_str();
		jv["OnProgrammableButton"] = Scripts.onProgrammableButton.c_str();
		jv["OnProgrammableButtonMouseUpDown"] = Scripts.onProgrammableButtonMouseUpDown;
		jv["OnAudioDeviceError"] = Scripts.onAudioDeviceError.c_str();
		jv["OnCustomRequestReply"] = Scripts.onCustomRequestReply;
		jv["OnContactNoteOpen"] = Scripts.onContactNoteOpen;
		jv["OnSimpleMessageRx"] = Scripts.onSimpleMessageRx;
	}

	uaConf.toJson(root["uaConf"]);
	root["currentAccountId"] = currentAccountId;

	// write accounts
	for (unsigned int i=0; i<uaConf.accounts.size(); i++)
	{
		UaConf::Account &acc = uaConf.accounts[i];
		Json::Value &cfgAcc = root["Accounts"][i];
		cfgAcc["enabled"] = acc.enabled;
		cfgAcc["name"] = acc.name;
		cfgAcc["autoAnswer"] = acc.autoAnswer;
		cfgAcc["autoAnswerCode"] = acc.autoAnswerCode;
		cfgAcc["autoAnswerReason"] = acc.autoAnswerReason;
		if (!acc.hide_reg_server)
			cfgAcc["reg_server"] = acc.reg_server;
		if (!acc.hide_user)
			cfgAcc["user"] = acc.user;
		if (!acc.hide_display_name)
			cfgAcc["display_name"] = acc.display_name;
		if (!acc.hide_auth_user)
			cfgAcc["auth_user"] = acc.auth_user;
		if (!acc.hide_pwd)
			cfgAcc["pwd"] = acc.pwd;
		if (!acc.hide_cuser)
			cfgAcc["cuser"] = acc.cuser;
		cfgAcc["transport"] = acc.transport;
		cfgAcc["reg_expires"] = acc.reg_expires;
		cfgAcc["dtmf_tx_format"] = acc.dtmf_tx_format;
		cfgAcc["answer_any"] = acc.answer_any;
		cfgAcc["publish"] = acc.publish;
		cfgAcc["ptime"] = acc.ptime;

		cfgAcc["hide_reg_server"] = acc.hide_reg_server;
		cfgAcc["hide_user"] = acc.hide_user;
		cfgAcc["hide_display_name"] = acc.hide_display_name;
		cfgAcc["hide_auth_user"] = acc.hide_auth_user;
		cfgAcc["hide_pwd"] = acc.hide_pwd;
		cfgAcc["hide_cuser"] = acc.hide_cuser;

		cfgAcc["stun_server"] = acc.stun_server;
		cfgAcc["outbound1"] = acc.outbound1;
		cfgAcc["outbound1Transport"] = acc.outbound1Transport;
		cfgAcc["outbound2"] = acc.outbound2;
		cfgAcc["outbound2Transport"] = acc.outbound2Transport;
		for (unsigned int j=0; j<acc.audio_codecs.size(); j++)
		{
			cfgAcc["audio_codecs"][j] = acc.audio_codecs[j];
		}
		for (unsigned int j=0; j<acc.video_codecs.size(); j++)
		{
			cfgAcc["video_codecs"][j] = acc.video_codecs[j];
		}
		cfgAcc["mediaenc"] = acc.mediaenc;
	}

	{
		int i = 0;
		std::list<HotKeyConf>::iterator iter;
		for (iter = hotKeyConf.begin(); iter != hotKeyConf.end(); ++iter)
		{
			struct HotKeyConf &cfg = *iter;
			Json::Value &cfgJson = root["hotkeyConf"][i++];
			cfgJson["keyCode"] = cfg.keyCode.c_str();
			cfgJson["modifiers"] = cfg.modifiers;
			cfgJson["global"] = cfg.global;
			cfgJson["action"]["type"] = cfg.action.type;
			cfgJson["action"]["id"] = cfg.action.id;
			cfgJson["action"]["scriptFile"] = cfg.action.scriptFile;
		}
	}

	{
		int i = 0;
		std::list<PhoneConf>::iterator iter;
		Json::Value &jPhoneConf = root["phoneConf"];
		jPhoneConf.resize(0);
		for (iter = phoneConf.begin(); iter != phoneConf.end(); ++iter)
		{
			PhoneConf &cfg = *iter;
			if (cfg.dllName != "")
			{
				Json::Value &cfgJson = jPhoneConf[i++];
				cfgJson["dllName"] = cfg.dllName.c_str();
			}
		}
		Json::Value &jOffered = root["phoneAutoloadOffered"];
		jOffered.resize(0);
		for (unsigned int k=0; k<phoneAutoloadOffered.size(); k++)
			jOffered[k] = phoneAutoloadOffered[k];
	}

	{
		Json::Value &jScriptWindow = root["ScriptWindow"];
		{
			jScriptWindow["LastDir"] = ScriptWindow.lastDir.c_str();
			Json::Value &jMRU = jScriptWindow["MRU"];
			jMRU.resize(0);
			for (unsigned int i=0; i < ScriptWindow.MRU.size(); i++)
			{
				jMRU.append(Json::Value(ScriptWindow.MRU[i].c_str()));
			}
		}
	}

	{
		Json::Value &jv = root["Translation"];
		jv["language"] = Translation.language;
		jv["logMissingKeys"] = Translation.logMissingKeys;
	}

	{
		Json::Value &jv = root["buttonContainers"];
		jv = Json::Value(Json::arrayValue);
		for (unsigned int i=0; i<buttonContainers.size(); i++)
		{
			jv.append(Json::Value(Json::objectValue));
			buttonContainers[i].ToJson(jv[i]);
		}
	}

	dialpad.toJson(root["dialpad"]);
	video.toJson(root["video"]);

	{
		Json::Value &jv = root["branding"];
		jv["appUrl"] = branding.appUrl;
	}

	{
		Json::Value &jLocking = root["locking"];
		{
			Json::Value &jhsp = jLocking["hiddenSettingsPages"];
			jhsp = Json::Value(Json::arrayValue);
			for (unsigned int i=0; i<locking.hiddenSettingsPages.size(); i++)
			{
				jhsp.append(locking.hiddenSettingsPages[i]);
			}
		}
	}

	return root;
}

int Settings::Write(AnsiString asFileName)
{
	if (!configWriteAllowed)
	{
		return 2;
	}

	Json::StyledWriter writer;
	std::string outputConfig = writer.write( ToJson() );
	return SettingsUtils::AtomicUpdateWithBackup(asFileName, outputConfig);
}

void Settings::_ScriptWindow::AddMru(AnsiString item)
{
	// check if item is already in MRU Lua list
	std::deque<AnsiString>::iterator iter;
	for (iter=MRU.begin(); iter != MRU.end(); )
	{
		if (*iter == item)
		{
			iter = MRU.erase(iter);
		}
		else
		{
			++iter;
		}
	}
	// push item on top
	MRU.push_back(item);
	while (MRU.size() > MRU_LIMIT)
	{
		MRU.pop_front();
    }
}

void Settings::_ScriptWindow::ClearMruItems(void)
{
	MRU.clear();
}
