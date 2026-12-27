/** \file
	\brief tSIP changelog
*/

/** \page changelog Changelog

Version 0.1.1:
	- lib project dependencies handled in a better way (#pragma link "re.lib",
	library search directory changed depending on current build configuration)
	- FIXED: possible Access Violation errors on quit or restart (caused by calling quit(0) from
	outside of worker thread)
	- added missing handling of transport and expires configuration parameters

Version 0.1.2
	- re/rem/baresip sources updated to version 0.4
	- winwave.c: fixes for small, non-recurrent memleaks
	- added baresip portaudio module and necessary PortAudio v19/DirectSound statically
	linked library; PortAudio is now default sound backend, WaveIn/WaveOut is left as
	an alternative
	- removed unnecessary parts from displayed call URI

Version 0.1.3
	- added speex codec module and library
	- added transmitted and received SIP message logging option
	- ua_find(): trying to match incoming requests using AOR if matching by Contact
	fails; matching by Contact only may cause interoperability problems
	(see <a href="http://www.developer.nokia.com/Community/Discussion/showthread.php?191636-Problems-with-incoming-VoIP-3.x-calls">
	Nokia: Problems with incoming VoIP 3.x calls</a>).

Version 0.1.4
	- re/rem/baresip sources updated to version 0.4.1
	- GUI: added auth username to configuration
	- GUI: fixed problem with temporary freezing when opening log window after long
	work time

Version 0.1.5
	- added baresip gsm module and statically linked gsm library
	- added module for G.726-32 codec and G.726 code from older SpanDSP version
	(copyright Sun Microsystems and Steve Underwood, public domain) 
	- added codec set configuration (enable/disable particular codecs)

Version 0.1.6
	- added local address setting (baresip "sip_listen" equivalent)

Version 0.1.7
	- updated re (0.4.5), rem (0.4.4), baresip (0.4.6) sources
	- log window: added "Save to file" to context menu and "Log to file" checkbox
	(duplicating settings)
	- added re-register button (forcing immediate re-registration)
	- eliminated GUI freezing when application was closing during registration
	that would fail due to no response from 2nd party
	- auto-answer with specified SIP code
	- added (very crude) call history
	- added redial button
	- making all: assumed that if sip: prefix is present uri domain
	does not have to be added (previously: unable to call
	i.e. sip:192.168.1.11 uri, call function was assuming that domain
	was not present if "@" in uri was not present)

Version 0.1.8
	- moved baresip code into separate static library (mostly to speed up
	often unnecessarly forced by TC++ whole project rebuilds)
	- dialpad: added A, B, C, D DTMFs
	- added Flash button (sent as DTMF event)
	- added Hold function
	- added blind transfer function

Version 0.1.9
	- Speed Dial panel with dialog-info subscription (BLF)

Version 0.1.10
	- FIXED: account configuration: password is not not required
	- FIXED: FLASH is no longer displayed as 'R' when dialing
	- FIXED: inconsistent application state when UA was restarted (configuration changed) during a call
	- making call with [Enter] in number edit field
	- auto-repetition for "backspace" button

Version 0.1.11
Added Accept header to SUBSCRIBE message.
Although it shouldn't be required (see RFC6665, 3.1.3),
Asterisk 11.9.0 is dropping these type of message with error: WARNING[14547]: chan_sip.c:27847 handle_request_subscribe: SUBSCRIBE failure: no Accept header: pvt: stateid: -1, laststate: 0, dialogver: 0, subscribecont: '', subscribeuri: ''.
Thanks to Barry Mercer for reporting.

Version 0.1.12
	- WebRTC Acoustic Echo Canceller
	- AEC configuration: none/Speex/WebRTC
	- fixed: problem with audio quality with WaveIn/WaveOut interface on some PCs (waveInUnprepareHeader misordering)

Version 0.1.13
	- separate audio module selection for audio source, output and output for ringing

Version 0.1.14
	- crude contact list / phonebook
	- json-cpp code moved into separate static library
	- fixed status text when account changed to account without registration
	- added CALL_STATE_OUTGOING, UA_EVENT_CALL_OUTGOING (feedback before contacting 2nd party on outgoing call)
	- added CALL_EVENT_TRYING, UA_EVENT_CALL_TRYING (info on receiving SIP/100)

Version 0.1.15
	- fixed audio device selection for winwave output (default device was always opened)
	- tray icon
		- File/Minimize to tray
		- status text as tray hint
		- "X" button minimizes to tray
		- settings: Start minimized to tray
	- cleanup: Hangup()/CALL_STATE_CLOSED code duplication
	- simple tray notifier window, related settings added; 

Version 0.1.16
	- replaced str_error calls in SIP replies with fixed text (when replying to re-INVITE with image media only invalid message was generated with "Unknown error" followed by empty line)
	- fixed minor built problems: reference to missing module with webrtc,
	not all projects included in main project group, missing (strangely only
	with particular TC++ copy installed) mmsystem.h include
	- fixed: no ring tones when working directory was different than application
	directory (e.g. when using start softphone01\tSIP.exe from batch file)
	- clearing BLF icon from speed dial panel when BLF subscription is disabled
	- settings: delay for the auto answer, randomized
	(for fuzzing purposes) from specified range

Version 0.1.17
	- fixed audio device enumeration in settings window
	- GUI scaling (main window)
	- intercom (separate, e.g. connected to speaker (not earphone) audio output on incoming INVITE with Call-Info with answer-after)
	- winwave: fixed handle leaks (waveInUnprepareHeader called after waveInClose, with invalid dev handle),
	problem found with MS Application Verifier
	- configurable buttons
		- type
		- caption and basic number
		- height, margin top, margin bottom
		- images selection: image hidden, images for non-BLF button type, for BLF terminated/early/confirmed state
	- setting: double width for speed dial


Version 0.1.18
	- additional configuration for BLF buttons: number dialed when button is pressed
	can be changed to different than number for subscription and depend on subscribed
	number state; this can be treated as generalized "Call pickup" function available
	e.g. on Yealink phones (to get identical behavior mark "early" for override and
	enter complete number that has to be used to pickup call from other extension on PABX)
	- new button type: unsolicited MWI (dislaying number of new and old messages on voice mail);
	image shown when there are new messages is shared with BLF "early" setting
	- new button type: MUTE

Version 0.1.19
	- browser integration
		- settings:
		- settings: WM_COPYDATA filter for elevated process (see MSDN: ChangeWindowMessageFilter) - this allows
		to pass command to softphone instance that is running with administrator privileges, most likely
		this would not be needed outside of special cases like running application under BDS 2006 debugger
		that requires it

Version 0.1.20
	- fixed command line execution when other instance was not found (accessing released memory)
	- settings: console-only mode

Version 0.1.21
	- changed registration expires in default configuration to 0; this disables registration
	by default - deregistration attempt from non-existent server (long timeout) is annoying
	and it's not very likely that default registration server address (i.e. localhost)
	would match user registrar
	- moved ring initialization to top level project (fixes issue with short
	ringtone being played even with auto-answer with zero delay)
	- separate ringtones selection for INVITEs with Alert-Info: info=<Bellcore-dr1> header (Bellcore-dr1 ... Bellcore-dr8)
	and for default ring; note: wav files have to be placed in application directory
	- new function and button type: mute ring
	- settings: action for "X" button in main window: minimize to tray or close

Version 0.1.22
	- FIXED: SIP/500 response was sent since v0.1.21 on missing Alert-Info
	- new setting for BLF button: action when button is pressed during call:
		- none (= no action, same as in previous version)
		- DTMF dialing with optional prefix to be added (prefix can be PABX transfer code
		or even "R" for FLASH if PABX supports it)
		- blind transfer using REFER (default)
	- (again) more console columns (up to 5 + 1 "basic") giving up to 55 buttons (up to 75 with reduced button height);
	minor cleanup to make adding more columns later easier (change EXT_CONSOLE_COLUMNS + add item to combobox in settings window)
	- version info: added file description (presented e.g. in Process Explorer and some firewalls)

Version 0.1.23
	- minor improvements to call history:
		- keeping only user part of URI from incoming call
		- size increased to 1000 entries
		- not skipping entries with duplicated numbers / URIs
		- storing call time
		- displaying call direction and completion
	- settings: shortcuts (local to the application)
		- hide application
		- answer/hangup call
		- equivalent of pressing configurable (console) button; for button ID check caption of button edit window
	- settings: width for console columns

Version 0.1.24
	- fixed console-only mode
	- switching to/from console-only mode does not require restart
	- note: you can use 0.0.0.0:XXXX to bind to specific port without entering any specific IP address
	- log: added timestamp to log entries with SIP sent/received messages
	- global hotkeys (hotkeys that work even when application is hidden);
	since it may be quite hard to find unique hotkey combinations use them
	sparingly - my recommendation would be using global hotkeys for show/hide app
	and answer/hangup and local hotkeys for other actions

Version 0.1.25
	- build options: instruction set changed to Pentium Pro for all projects and targets
	- TimeCounter.h: time measurement utility for basic testing
	- setting focus to call number edit box on startup and when application is called with
	global show/hide hotkey (allowing dialing number without using mouse while keeping application
	hidden normally)
	- hotkeys: new action available: redial (although same effect can be
	achieved by assigning redial function to one of the speed dial keys
	and then assigning this button as action)
	- fixed: unitialized values for new hotkey button (i.e. "global" checkbox
	often set by default)
	- fixed: halt in global buttons unregister loop
	- contacts: note field added
	- contact note popup window (auto popup on incoming and/or outgoing call if note is not empty and specified option is set);
	window position and size is stored in configuration
	- new button type: show contact note popup

Version 0.1.25.1
	- fixed regression (0.1.25): "Cannot focus a disabled or invisible window" exception when starting minimized to tray
	- Branding.[h|c] - common application name/protocol handler definition to reduce differences between branded and regular version

Version 0.1.26
	- (very basic) call recording
		- settings: on/off switch (all calls are recorder automatically when enabled)
		- writing files to \recordings subdirectory
		- filename contains date, time, direction ("1" for incoming, "0" for outgoing) and 2nd party number/URI encoded in base64
		- output format: WAV, both direction mixed into single channel, PCM 8000sps, 16bit (~55MB per hour)

Version 0.1.27
	- recording can be disabled and hidden altogether (e.g. for legal reasons) without recompiling
	by opening executable with resource editor and changing "RECORDING_ENABLED" string to any
	other value; for extra protection from user manipulation Yoda's Protector or similar tool may be used
	- settings window can be closed with Esc key
	- new hotkey action type: call to number from clipboard (select number in web browser, hit Ctrl+C and
	than assigned global shortcut to call; I'd suggest using global hotkey with Ctrl, e.g. Ctrl + Browser Forward Key for this purpose)
	- fixed: global hotkeys not working with Win Vista and earlier systems because of MOD_NOREPEAT flag used;
	added OS detection and app-based antirepeat (with 1s timeout) for systems older than Win7
	- settings: restore minimized / bring main window to front on incoming call
	- settings: show tray notifier window on outgoing call (e.g. when using global hotkeys)

Version 0.1.28
	- DLL plugin system for interfacing external devices
		- implemented interface for EX-03 USB phone (aka @phone); most likely compatible
		also with EX-02 and few other similar devices 
	- FIXED: incorrect parameter (branding module not used) in protocol handler links
	- protocol handler: added "ANSWER" parameter (next to "HANGUP")

Version 0.1.29
	- FIXED: global hotkey unregistration and phone interface shutdown with "X" button when
	this button was configured to minimize to tray; added TfrmMain::Finalize()

Version 0.1.30
	- FIXED: regression: call history not saved on system shutdown (WM_ENDSESSION handler)
	- fixed handling of missing plugin DLL
	- contacts: CSV import

Version 0.1.31
	- contact note popup and contact node editor: URLs are highlighted and opened in default browser when clicked
	- recordings: custom directory can be set for output (e.g. located on shared network drive)
	- added exe location to "About" window (click to open application directory)
	- call duration is displayed in "Connected" state

Version 0.1.32, 0.1.33
	- recording: encoding of number/URI in wav file name changed to filesystems-safe RFC 4648 version of base64
	- new button type: HTTP query - open specified URL (e.g. search engine or web-based corporate database) with
	number from last (or current) incoming call passed as parameter; by default google is used
	- settings: added RTP/RTCP local port range selection

Version 0.1.34
	- presence subscription (application/pidf+xml) sharing images with BLF (new button type)

Version 0.1.35
	- presence button shares more settings with BLF: when pressed in-call works as blind transfer or DTMF sequence with optional prefix for attended transfer
	- new button type: UNREGISTER
	- recording: option to record calls in stereo, that is each call side into separate
	wave file channel; useful e.g. for echo and delay testing; note: this doubles resulting file size (effectively 256kbps, 110MB/h)

Version 0.1.36
	- fixed regression (0.1.35) in single channel call recording
	- added baresip aufile (wave file as sound source) adapted to Win32
        - presented as another (next to WaveIO and Portaudio) sound module for audio input
		- requires S16LE, 1ch, 8kSps wave file, located in application directory
		- call is disconnected at the end of file
		- allows making call with no system sound device (MB with jack auto detection)
		- poor man's voicemail (when combining announcement with silence at the end with call recording and auto answer)
	- ACTION_SHOWWINDOW (SHOWWINDOW command line parameter) - bring application from tray
	- new setting: single instance (bring previous instance to front if already running); uses SHOWWINDOW action and
	same mechanism as click-to-call

Version 0.1.36.1
	- FIXED: problem with ring and wave source files selection (case sensitivity)
	
Version 0.1.36.2
	- updated (C) date in About window
	- FIXED: in default configuration input device type was set to wave file (while file itself was not selected
	resulting in immediate call drop)
	- FIXED: NUL (0) characters were written in log file at the end of every line; strangely neither notepad nor notepad++ don't care about it

Version 0.1.37
	- new button type: execute arbitrary application; may be used to run RecordViewer or e.g. notepad passing
	number from last call as part of command line arguments or file name to open/edit

Version 0.1.38
	- new function: RTP streaming (paging, sender only)
		- new button type
		- target address can be specified as unicast or multicast (e.g. 192.168.1.10:4000)
		- for each button that starts streaming separate wave file to stream can be specified;
		if wave file is not specified then default audio source from configuration (e.g. microphone) is used
		- note: at the moment only G.711a can be used for streaming and enabling G.711a/u in configuration is required
		- extended plugin interface while keeping it backward compatible (optional functions to be exported by dlls)
			- SetPagingTxCallback - set function to be called by dll to start paging
			- SetPagingTxState - inform dll about started/stopped paging
	- account settings: added outbound proxy (equals to baresip outbound1 parameter for account but by convention - same as with SIP server - sip: prefix should not be included)
	- minor cleanup for account configuration window with separating
	basic settings (server, UDP/TCP, user, password and registration Expires/disabling)
	from optional extra settings

Version 0.1.39
	- FIXED regression (0.1.34): not working MWI
	- handling NOTIFY with "Event: talk" (answering call remotely, intended for interoperability with some CRM using asterisk AMI to control softphone), new setting in "Call" tab

Version 0.1.40
	- configuration of programmable buttons moved to separate file (tSIP_buttons.json)
	to reduce main configuration file grow and possibly make it easier to share keys configuration
	between users or application instances
	- if new keys config file is not found application will try to create it by
	moving settings from main config file; if earlier application version would be started
	next (downgrade) it would not find new settings so manual JSON merge may be needed
	- maximum number of side-car columns increased from 5 to 12 giving up to 132 programmable buttons
	(with reduced buttons height: up to 180); note that to use full 12 columns with default column width
	screen with 1440px width would be required
	- FIXED: problem with inconsistent side-car columns order when switching number of columns without restart
	- added "Reset all" button to edit window for programmable buttons
	- minor changes to programmable button edit window: separated visual settings
	- custom background colors (including system colors) can be assigned for programmable buttons (visual grouping for BLF)
	- FIXED: if programmable button with type = Disabled was clicked there was log line: "Unhandled BTN type = some_big_number"
	- SpeedDial button type shares with BLF and Presence setting for action when pressed during call (DTMF or transfer)

Version 0.1.41
	- FIXED: with message logging: message body was not displayed (only headers) for incoming messages
	- added action (= new possible keyboard shortcut): toggle sidecar
	- modified settings window (categories tree on the left side)
	- separated network settings (bind address, RTP ports)
	- Polycom-style Call-Info: Answer-After=X in incoming invite is recognized (in addition to previous Call-Info: <uri>;answer-after=X)
	- new account setting, "answer any"; if enabled account is treated as "local account" and used
	to process any incoming message that would be otherwise answered with SIP/404 if account for which
	it was intended was not found; intented to allow using softphone for some testing purposes like
	simulating PABX that is processing any call

Version 0.1.42
	- [Display Name] is used as description line if number was not found in phonebook
	- new setting: show only user part (if present) of URI as CLIP
	- Contacts: filter matches also phone numbers / URIs
	- added filtering to call history
	- call history stores display names from incoming INVITEs
	- call history displays contact names if available, then display names and finally numbers if names are empty
	- FIXED: memleak: contact_any
	- added G.722 codec; note: WebRTC AEC is currently disabled for 16kHz sampling

Version 0.1.43
	- added jitter buffer configuration - intended for special cases like using VoIP over poor quality VPN
	- new button type: SCRIPT (Lua scripting, number preprocessing)

Version 0.1.44
	- quick fix for problem with passwords containing "@" (problem with AOR decoding solved by passing password separately when creating account)
	- codec selection (PCMA/PCMU/G.722) for paging; make sure that selected codec is enabled in configuration
	- added (optional) network adapter selection that may help with other than expected SDP c line address if there are multiple network adapters installed: adapter list dump in log on startup,
	new setting in "Network" tab - use full adapter ID, on windows with curly brackets

Version 0.1.45
	- DLL modules (to be placed in "modules" subdirectory); only codec modules are handled at
	the moment
	- G.729 codec module built with Code::Blocks/MinGW
	- changing tray icon on missed call or new voice mail image (MWI)

Version 0.1.45.1
	- call history popup menu:
		- add/edit contact
		- copy number to clipboard
		- HTTP query (same as with programmable button, opening browser searching with google for number by default)
	- contact editor can be closed using Esc
	- 3 numbers per contact; first non-empty used as default when calling using double click, use popup menu to call using specific number
	- added "Company" to contacts
	- new setting: Contacts: Filter using contact note
	- [Enter] in contacts and history filters moves focus to list

Version 0.1.45.2	
	- minor fixes to GUI scaling + button images
	- changed handling of button images larger than 16x16 - images are centered but not cropped
	- button labels are transparent and on front thus button image can be used as sort of background
Version 0.1.45.3
	- added background image selection for dialpad
Version 0.1.46
	- turned off TabStop for dialpad 0...9*# buttons
	- FIXED: memleak when restarting stack (i.e. changing configuration) or closing application while paging is running
Version 0.1.46.1
	- Branding: using application name and default name for integration protocol from resources stringtable
Version 0.1.46.2
	- FIXED: for HTTP query function full SIP URI (not number) from current incoming call was used
Version 0.1.46.3
	- additional setting for HTTP query function: starting automatically on incoming call or when incoming call is accepted

Version 0.1.47
	- plugin interface: added GetNumberDescription() function (get phone number description from
	phone book or possibly other future data bank)
	- text-to-speech plugin (talking ringtone)

Version 0.1.47.1
	- new setting in "General" tab: "Do not beep when using [Enter] in main window to dial or transfer call" - this
	beep was unintentional but I guess someone might get used to it as a confirmation signal
	- new setting: "History"/"Do not store history to file"

Version 0.1.48
	- [BREAKING] codecs settings from previous version are not preserved; PCMU + PCMA are set as default
	- [BREAKING] codecs from dynamic modules (i.e. G.729) are not enabled by default after loading module
	- new, "correct" (as intented in baresip) way of configuring audio codecs, allowing
	independently enable/disable codecs if there are multiple codecs registered from single module
	and prioritize enabled codecs
	- codecs settings are now associated with account, although since number of accounts
	is limited to 1 at the moment - separate "Codecs" tab in settings is kept
	- codec selection for RTP streaming no longer requires separately enabling specified codec in configuration
	- added L16 codec (unchanged baresip module)
	- added L16/44100 to codec selection for RTP streaming; note that with default 20ms ptime these frames would be fragmented
	- added ptime setting to RTP paging
	- RTP timestamps are starting from random value and few other minor fixes from re/rem/baresip

Version 0.1.49
	- new settings in "General" page: custom main icon file (.ico) and custom tray icon image for unanswered calls notification (.bmp, 16x16), both from /img/ subdirectory;
	this is intended to help to distinguish multiple application instances (possibly using each instance for separate account) running simultaneously
	- background image can be assigned to tray notifier
	- tray notifier settings moved to separate page
	- new settings: "Hide settings" that may be used to protect configuration from end user, in particular if combined with restricting write rights for main configuration file

Version 0.1.50
	- support for Access-URL header in incoming INVITE (http://documents.polycom.com/topics/80391) - opening page specified in SIP message
    - settings: open manually, open depending on "mode" parameter or always open automatically	
	- new button type: "Access SIP URL" for opening received URL manually

Version 0.1.51
	- RTP timeout ("Network" tab) - disconnecting call when no RTP packets are received for specified time; improving resilience to network problems in scenarios when softphone is running unattended with auto answer
	- new button types: switching audio source and audio output during call ("speakerphone")

Version 0.1.52
	- included speex audio preprocessor module from baresip (i.e. speex-based denoise for microphone path)
	- settings: AEC card renamed to "Audio Processing", including AEC and audio preprocessor settings
	- adding audio filters to chain continues if filter installation fails for one of the filters
	(WebRTC EC supports only 8kHz codecs at the moment; if e.g. G.722 was used with WebRTC EC then recording was not running)
	- no onmouseover for programmable buttons (looking bad on touch screen when mouse cursor is not visible and button is still down), replaced with onmouseup/onmousedown
	- no focus for Call/Answer and Hangup buttons; assumption: local hotkey would be better way to terminate call than tab-cycling
	- settings: disabling context menu for speed dial panels / programmable keys in order to prevent accidental editing when using with touch screen
	- added L16/48000 to codecs set
	- settings: logging: log file flushing (disabled by default to reduce disk activity)
	- settings: logging: log file size limit, 10MB by default, resetting file if exceeded
	- settings: added button to refresh DLL plugin list

Version 0.1.53
	- audio source switching works also with RTP streaming (paging)
	- Lua scripting (integrated):
		- scripts can be executed on events (on call state change, on streaming state change - previously only when button was clicked)
		- added new setting page to assign event scripts
		- ScriptExec: context map for multiple scripts running simultaneously
		- added function SwitchAudioSource (e.g. SwitchAudioSource("aufile", "test.wav"))
		- added function SendDtmf (e.g. SendDtmf("1234*#))
		- added function BlindTransfer (e.g. BlindTransfer("123"))
		- added function GetCallState (returning int as in Callback::ua_state_e enum)
		- added function IsCallIncoming()
		- added function GetCallPeer() (returning either caller or called number)
		- added function GetStreamingState() (returning int as in Callback::paging_tx_state_e enum)
		- FIXED: added missing Sleep(miliseconds) function
		- added function set to pass variables (states) between script(s) executions:
			- SetVariable("name")
			- value, isset = GetVariable("name") (returning 2 variables, isset == 0 if variable with that name is not set)
			- ClearVariable("name")
			- ClearAllVariables()
		- added GetInitialCallTarget() and SetInitialCallTarget(number) functions allowing to override number dialed by the user and use softphone for call origination
	- settings/Speed Dial: option to ignore presence note (text from server displayed as second line)

Version 0.1.54
	- FIXED: making more than one simultaneous outgoing call was possible
	- FIXED: WebRTC AEC config was not read back from setting file
	- Lua scripting: added ShellExecute() function (avoiding command line that is displayed by os.execute())
	- Lua scripting: added "on timer" script

Version 0.1.54.1
	- settings: added option to set custom User-Agent

Version 0.1.55
	- Lua scripting: added GetRegistrationState() (returning values as in Callback::reg_state_e)
	- Lua scripting: added SetTrayIcon("fileFromImgSubdir.bmp"); on my PC it seems to require 8-bit bmp files for correct transparency handling
		- note: after first function run tSIP stops updating tray icon on its own (regular icon or unanswered call/MWI notification icon)
	- Lua scripting: added "on registration state" script
	- Lua: changed path search order to avoid CodeGuard problems in debug build
	- plugin interface: plugins can now set script variables
	- Lua scripting: added "Answer()" function
	- Lua scripting: added "MessageBox" function - direct equivalent of WinAPI function with same name but with window handle parameter skipped

Version 0.1.56
	- Lua:
		- added "on startup" (running once) script selection
		- added SetButtonCaption(btnId, text)
		- added SetButtonDown(btnId, state) - set button to "pressed" state or back
		- added SetButtonImage(btnId, file.bmp) - set image for for btn #btnId
		- added PluginSendMessageText(dllName, text) - method for passing data/control from script to plugin
		- added srcType, srcTypeIsSet = GetExecSourceType()	and srcId, srcIdIsSet = GetExecSourceId():
		function set that allows reading execution
		context (i.e. how the script was started, id of the button that script was associated to);
		this allows using same script file for multiple buttons
		- added InputQuery, allowing to take text input from the user, direct equivalent of VCL function with same name:
		text, isAccepted = InputQuery(caption, prompt, defaultText)
		- added GetRecordFile() function (returning name of call recording file, empty string if there is no recording);
		valid after call is established (recording started), cleared on new call, intented to be used mostly at CALL_STATE_CLOSED state
	- added command line APP_QUIT action (can be used as "tsip /tsip=APP_QUIT" from command line or from browser
	through tsip:APP_QUIT link); this action causes previous application instance to quit and is intented
	to help with provisioning based on swapping configuration files with downloaded ones (it should be done when application is not running, otherwise configuration file would be overwritten)
	- "Number" label and edit are not displayed when editing "Script" button

Version 0.1.56.1
	- Lua updated to version 5.3.4 (support for integers and bitwise operators)
	- Lua: added "on BLF (dialog-info) state" event script; numeric ID of the contact that changed state is passed through GetExecSourceId()
	- Lua: added function returning phone number and BLF state for specified contact ID
		(to be used inside "on BLF state" event script):
		number, state = GetBlfState(contactId)
	- Lua: added "tsip_winapi" built-in module, intented to hold some functions corresponding
	directly to Windows API and act as namespace; this module need to be imported with "require" and included functions are not put into global table directly
		- FindWindow
		- SendMessage
		- MessageBox (duplicating same function in global namespace at the moment)
		- Beep (duplicating same function in global namespace at the moment)

Version 0.1.56.2
	- added option to start recording in call progress (early media / ringback) state

Version 0.1.57
	- new setting, replacing option added in 0.1.56.2 (breaking compatibility): recording start
	can be set to manual (using Lua script), on call confirmed or on call progress
	- Lua: added function to manually start call recording (if not started automatically)
		status = RecordStart(filename, channels)
	where filename = full path and name for record file to create, channels (1 or 2) = mono or stereo (independent channels for call parties) recording
	- Lua: added GetExeName() function, returning full path and application exe name
	- Lua: added GetRecordingState() function, allowing to check if recording is running; might be used
	if few buttons / scripts able to start recording are defined

Version 0.1.57.1
	- added ptime configuration (Account tab, as in baresip)
	- Lua: added ForceDirectories(dir) function, same as VCL function but returning 0 on success - to be used before
	RecordStart() if target directory does not exist yet; requires fully-qualified path,
	usage: ForceDirectories("D:\\test\\test123")
	- button edit window can be closed using Esc

Version 0.1.57.2
	- dial buttons, Dialpad/Contacts/History tabs and sidecar open buttons no longer hold the focus (thus focus is always in number edit field allowing using keyboard for dialing and DTMFs all the time)
	- digits entered in number edit during call are generating DTMFs
Version 0.1.57.3
  - removed trailing newline from text returned by strerror()
  - fixed "Unknown error" log entries after e.g. normal call clearing by second party, added some more descriptive messages
Version 0.1.58
	- reason for registration failure (e.g. 404 Not Found) is shown in status bar (might not fit with long register server name
	but should be visible if sidecar is open)
	- added "on dial" script, running when user presses one of dialpad keys or is editing main number with keyboard; purpose: generating local audio feedback for dialed digits and DTMFs
Version 0.1.58.2
	- Lua: added GetCallInitialRxInvite() function, returning full text of first incoming INVITE of incoming call; allows to extract and process custom header lines from "on call state" script, e.g. using Remote-Party-ID to show extra CLIP on one of the buttons
	- Lua: added function description = GetContactName(number) to get contact description
Version 0.1.58.3
	- settings: added option to force "Contact" user (instead of default hex string)
Version 0.1.58.4
	- Lua: added GetRxDtmf() function, returning single DTMF sign (or empty string) from reception queue; sign is removed from queue
Version 0.1.59
	- added software volume control for both directions
Version 0.1.59.1
	- FIXED: inconsistent application state when handling incoming REFER (call being transferred)
Version 0.1.59.2
	- added simplified handler for out-of-dialog REFER - this is supposed to work with ANVEO CTI; as this seems
	little dangerous this is opt-in feature with new settings in "Calls" tab added;
	node: depending on setup using "Answer any" account option might be required
Version 0.1.59.4
	- added kiosk mode ("General" tab)
	- added new button types: show settings (blocked if "Hide settings" is used), minimize, show log and exit
	- increased max value allowed for GUI scaling setting to 500%
	- fixed scaling for phonebook and call history list columns width
	- added "Hide mouse cursor" option ("General" tab)
	- added option to set 2 caption lines for programmable buttons, e.g. description + number for BLF button
Version 0.1.60
	- added separate audio output device selection for ring
	- application version is stored in configuration to help with seemless upgrade (now: copying alert sound device to ring sound device for older version)
Version 0.1.60.3
	- added "nullaudio" input (generating silence) and output (discarding samples) audio device;
	intended to be used on machines with no audio I/O, e.g. with no microphone connected and autosensing jack,
	virtual machines or when running as service
Version 0.1.60.4
	- added "Display"/"Decode Display Name (UTF) to local (ANSI) code page" parameter

Version 0.1.61
	- attempt to remove bug related to TCP transport - reported 100% CPU load on disconnection,
	simingly fixed by additional conn_close(tc, 0) in tcp.c on recv() error
	- Settings/Calls: custom/extra header lines can be added to outgoing INVITEs (e.g. Call-Info with answer-after or Answer-After to make second party answer call automatically)

Version 0.1.61
	- increased configuration value limit for jitter buffer from 200 to 1000 frames
	- Settings window position changed from poDesktopCenter (in my configuration with two monitors: 1280x800 + 1920x1080 connected with VGA
	window was placed mostly on second screen even if it was turned off at the moment) to poScreenCenter

Version 0.1.62
	- removed "tool" line from SDP - suspected to be causing "488 SDP Parameter Error In SIP Request"
	error when calling using t-mobile.de operator
	- settings: added GUI scaling for tray notifier window
	- added Lua ShowTrayNotifier(description, uri, incoming) function (mainly for testing)
	- neither Answer nor Hangup button is active by default in tray notifier window
	- FIXED: bug in limiting tray notifier window position resulting in not restoring previous position if notifier was near the screen right/down edge
	- interoperability (supervoip.pl, some other German operator): using username as default contact name if contact name is empty instead of semi-random contact name based on memory address
	- "level" label in settings disabled for audio preprocessing
	- added hints for volume reset buttons
	- settings window moved from desktop center to screen center position
	- added Settings/Delete call history menu item (deleting immediately history file content and clearing items from dial combobox)
	- Log and "About" windows can be closed with Esc
	- if call is closed from reason other than normal disconnection - call state label displays reason (e.g. "488 Not Acceptable Here", "480 Temporarily Unavailable") for 8 seconds

Version 0.1.62.1
	- added options to hide "View" and "Help" menu (limiting access for the operator together with option to hide settings menu)
	- new command line option: PROGRAMMABLE_BTN_xxx (i.e. /tsip=PROGRAMMABLE_BTN_xxx) - simulating programmable button with ID = xxx (0...100+) being pressed
	- added Lua GetUserName() function, returning user name from configuration - intended to be used to differentiate instances

Version 0.1.62.2
	- FIXED: due to hazard between callback and control queues ring audio might be started after call ended (for calls with CANCEL immediately after INVITE) and not stopped; forcing ring stop on end of call event

Version 0.1.62.3
	- new settings: "Show main form when answering call" and "Hide tray notifier when answering call"
	- added "General (2)" settings tab

Version 0.1.63
	- Lua: added ProgrammableButtonClick(buttonId) function - simulating clicking on specified button
	- numeric code is added to text (quite often meaningless "Unknown error") generated by strerror
	- registration client: reduced "failwait" saturation time, i.e. maximum time to retry registration from 1800s to 300s (time is randomized and increases exponentially up to this limit)
	- subscription client: removed RESUB_FAILC_MAX limit, added "failwait" similar to registration with 900s limit

Version 0.1.64
	- added "logrotate" mechanism; configuration: number of old files to keep (0...5)
	- added queues as new mechanism for connecting scripts and plugins (similar to variables)
	- added Lua FindWindowByCaptionAndExeName(caption, exeName) function
	- added sxmlc library source to re
	- BLF buttons can now show remote identity and call direction (number calling / number called) as 2nd line (opt-out)
	- fixed few error log lines

Version 0.1.65
	- FIXED: nullaudio audio output module not working in release build due to unitialized variable
	- FIXED: project dependency on gsm.lib not showing in IDE
	- command line: target starting with "sip:" is treated as direct IP call
	- FIXED: (repeated) delayed auto-answer on answer error
	- added options to set custom application title and main form caption
	- added speex resampler to aufile (wave file) audio input module
	- added window ("Tools" menu) for script editing / ad hoc scripting based on Scintilla (this is making script plugin obsolete)
	- script editor can be used directly from settings window (script assignment) editing existing script or creating new one
	- rewritten reading main config and button config file - using previous values as defaults when reading JSON
	- added RefreshAudioDevicesList() and GetAudioDevice() Lua functions
	- added UpdateSettings(jsonText) Lua function

Version 0.1.66
	- separated few settings into "Locking" tab (kiosk mode and other settings disabling functionality)
	- added "Hide Tools menu" option
	- fixed wrong interpretation of number of console column settings (broken in 0.1.65)
	- corrected main window height to match exactly default console buttons height (broken in 0.1.65)
	- added Lua WinAPI GetAsyncKeyState() function - allowing to e.g. modify script button action depending on Ctrl/Shift/Alt state
	- added options to record only one side of the call (local or remote)
	- extended Lua RecordStart(file, channels, side) function; third (optional) argument specifies which side(s) of the call should be recorded (0 = both/mixed, 1 = local, 2 = remote); third parameter applies only to single channel recording (channels = 1), otherwise call parties are recorded in separate left/right channels as previously
	- added command line option to specify settings/profile directory; allows sharing single exe by multiple instances or multiple users; example: tSIP.exe /profiledir="E:\zrzut\aa bb"
	- added Lua funcion: GetProfileDir()
	- added "Hide tray notifier when call is auto-answered" setting
	- FIXED: UTF8 decoding not applied to BLF remote identity display name
	- added P-Asserted-Identity handling
	- added REINVITE event handling (updating CLIP from PAI)
	- added BLF settings: "Keep previous remote identity info if remote identity is missing in notification" and "Ignore or clear remote identity if call state is set to terminated"
	- added Lua PlaySound() function (WinAPI equivalent in tsip_winapi module)
	- script window accepts file drag-and-drop
	- added "on programmable button" script event and "SetHandled" Lua function
	- added Lua GetButtonType(btnId) and GetButtonNumber(btnId) functions

Version 0.1.67
	- FIXED: missing checking if "on programmable button" event script was set (problem of 0.1.66)
	- added separate width setting for each speed dial column
	- added missing onClick handler to label2 of programmable button
	- using PAI from 200/OK reply (updating calee number/name after pickup)
	- added Help/Troubleshooting function
	- added main window height setting
	- added option allowing to hide speed dial toggle button
	- added option modifying behavior on audio error (not disconnecting call) - Call settings tab
	- added "on audio device error" script event	
	- added audio device error event to plugin interface
	- extended plugin interface with capability of running scripts
	- extended plugin interface: SetProfileDir(dir) function
	- change wav audio source: releasing input file immediately after reading
	- FIXED: error handler possibly not being called for resampled aufile
	- prevent divide by zero exception if switching to nullaudio before CONFIRMED state
	- new plugin: Text-To-Speech input

Version 0.1.68
	- added options hiding sensitive account settings
		- intended to increase security when using on shared PC
		- selected settings are not visible in GUI and not stored in file
	- double click on plugin list enables/disables selected plugin
	- added math.random() to Lua call loop example
	- added setting to not use "sip:" as direct IP call mark from command line
	- added "Show main form when making call" option, intended to be used when making call with global shortcut, command line or protocol handler
	- moved some code into common.lib project
	- Troubleshooting function: added checks for no and too many codecs
	- call history: added settings to prefer PAI information for display and for dialing
	- scripting: break signal is sent to running scripts before exiting application
	- fixed tab order in contact editor window
	- added hint with additional info for call history entries
	- default configuration / first run: added extra button with hint that buttons can be edited with right-click

Version 0.1.69
	- added option formatting call duration in call history as minutes:seconds
	- added codec name to history (hint, opt-out)
	- storing history window list column widths in settings
	- Lua: added codecName = GetCallCodecName() function
	- added hints to software volume constrol sliders
	- added scaling to main window height setting (may need manual changing when upgrading if scaling was other than 100%)
	- Lua: added PluginEnable(dllName, state) function, e.g. PluginEnable("TTS.dll", 1)
	- account settings: added configuration (RFC2833 / SIP INFO) for "DTMF" transmit method
	- added configuration for logging window font (default font looked ugly under Wine)
	- jsoncpp.lib: added few convenience functions and AnsiString handling
	- Lua: added MainMenuShow(state) function (state = 0/1)
	- added options ("Locking") hiding main menu and status bar
	- FIXED: browser integration: previous window not being found if custom window caption was used
	- FIXED: browser integration: commands from links like tsip:HANGUP not working
	- scripting: added second timer as event source
	- Lua: added SetButtonCaption2(btnId, text) function
	- Lua: added state = GetButtonDown(btnId) function (state = 0/1)
	- script window: added example determining event source type and id for script
	- increased command and callback queues sizes to 1024
	- mechanism for sending sustom requests
		- Lua: requestId = SendCustomRequest(uri, method, extraHeaderLines), e.g.<br>
			local requestUid = SendCustomRequest("sip:192.168.1.12", "OPTIONS", "Accept: application/sdp\r\nContent-Length: 0\r\n\r\n")
		- Lua: ClearCustomRequests() - deleting state of all custom requests
		- Lua: DeleteCustomRequest(requestId)
		- Lua: uri, method, extraHeaderLines = GetCustomRequest(requestId)
		- Lua: haveReply, error, sipStatusCode = GetCustomRequestReply(requestId)
		- Lua: replyText = GetCustomRequestReplyText(requestId)
		- "on custom request reply" script event
		- script window: example for scanning local network with OPTIONS
	- some effort to improve aufile work on low-end PC (Atom N270, L16/44100, 10ms framing) - using waitable timer
	- some code cleanup and reorganization for tSIP.exe project
    
 Version 0.1.70
    - added aufile_mm audio source module (wave file with multimedia timer - working better on low end PC)
    - Lua:
        - added ApplicationClose()
        - added SetCallTarget(target) for preprocessing number with "on make call" script event, e.g. removing some of the pasted characters
    - added "Do not pass parameters to previous instance" setting (example use: launch application for single call and forget, closing application after the call)
    - add button opening recordings folder
    - FIXED: plugin profile directory was not updated on plugin reload
    - HWND_TOPMOST/HWND_NOTOPMOST trick bringing window to front on incoming call
    - Troubleshooting: add checking for Windows private IP
    - more convenient network interface selection - interfaces list
    - stopping wav playback (e.g. busy.wav) on Hangup button
    - added winwave2 module - thread-based
    - added simple AGC for RX direction
    - added portaudio suggestedLatency settings
    - FIXED: problem with tray notifier not closing when application was minimized
    - FIXED: wrong call history entry on outgoing unanswered call if PAI was used
	- added very basic support for call messaging

 Version 0.1.71
	- using ofNoChangeDir for open/save dialogs, disabled ofHideReadOnly for open dialogs
	- Lua: added GetAudioErrorCount() function, returning counter incremented when audio file ends
	- Lua: added GetAudioRxSignalLevel() function
	- added "Lenny" example
	- extracting number from PAI also on outgoing calls
	- added button opening script editor for programmable button edit window
	- settings window: separed few items from "General" to "Branding" tab
	- added Opus codec
	- FIXED: no playback for short aufile files
	- winwave play: trying to keep audio frame size more consistent
	- moved dynamic modules loading before account initialization (fixing problem with G729.dll)
	- added option enabling additional aubuf debugging logs
	- Lua: added ReadContacts() functions, re-reading whole phonebook from JSON file

 Version 0.1.72
	- file (path) can be assigned to each contact / phonebook entry
	- new button type: "Contact file" - opening (using ShellExecute "open") file associated with last contact entry on request
	- options to automatically open file associated with contact on incoming / outgoing call 
	- added "on contact note open" script event and AppendContactNoteText Lua function
	- added display name configuration for account
	- selected but not found audio device (e.g. detached USB device) is shown on the lists with [NOT FOUND] text
	- FIXED: log file size setting
	- added Portaudio locking (possible crash if audio devices are enumerated in script e.g. on startup)
	- hotkey editor: hidden ID selection if not applicable for particular action type
	- FIXED/improved: MESSAGE to window matching for incoming text messages (IM)
	- added target display to text message window caption
	- added sound played on incoming MESSAGE
	- passing back status for sent MESSAGE, displaying in windows if status is other than SIP/200
	- FIXED: ringtone files not being updated if edited manually
	- added bitmaps/icons from Andi Topp (/img subdirectory, opt-in)
	- bitmaps for buttons from main window (backspace, microphone, speaker) are now configurable
	- added window for patching settings with JSON - paste part of configuration or drop JSON file to change configuration without looking through settings window
	- added new button type: user agent restart
	- added new button type: send text message (IM)
	- Lua scripting: added SendTextMessage(uri, text, sendImmediately) function
    
Version 0.1.73
	- plugin interface: added function allowing adding tray context menu item from plugin, making tSIP suitable to work as host for general purpose plugins
	- plugin interface: added function setting application status
	- new plugin: https://github.com/tomek-o/tSIP-plugin-HTTPstatus - showing temperature/humidity/pressure from my sensor as tray hint
	- new plugin: https://github.com/tomek-o/tSIP-plugin-SystemShutdown - suspending (S3/S4) or turning off PC at specified time
	- added Lua SetAppStatus function
	- added inband DTMF generation option
	- contact hist and call history: added options to send MESSAGEs
	- added Lua example for SendTextMessage
	- text editor in JSON configuration patching window changed to Scrintilla
	- increased size of account audio codec list to 16
	- jsoncpp: added Value::getString()
	- handling incoming MESSAGEs: reply code and reason can be specified, softphone can be configured to not reply for incoming MESSAGE, generating timeout
	- added Lua example sending single SIP request
	- added StaticCheck.h / C++ STATIC_CHECK
	- added pause function for recording
	- new button types: recording start (starting with default parameters or resuming), recording pause
	- new script event: on recording state
	- Lua: added GetRecordingState(id) function
	- added option to not restore taskbar button (hopefully helping with Windows RDP taskbar mess)
	- show received reply status reason text for sent MESSAGE to the user
	- minor changes for compatibility with early BDS2006 release, some cleanup, changed the way re compatibility with TC++ is achieved

Version 0.1.74
	- fixed some __WIN32__ typos from 0.1.73
	- merged some re/rem/baresip updates
	- change tray icon if initialization fails
	- logging: clearing whole TRichEdit instead of removing oldest content line by line
	- added Lua UpdateButtons(json) function
	- added window for patching buttons configuration
	- automatic restart on initialization error (e.g. temporary problem with network card resulting in bind failure)
	- few other minor fixes

Version 0.1.75
	- contacts: differentiate popup menu depending on contact number/uri count
	- added option to not create tray icon
	- added option to hide dialpad
	- changing tray icon on registration error
	- fixed resizing of contact editor window: added constraints, changed anchors, changed labels text
	- translation mechanism (only for few base controls at the moment)
		- JSON translation files (structure: key -> text) in translations subdirectory
		- UTF8 to ANSI conversion - depends on current code page for non-Unicode applications
		- translation file selection: "General" settings tab
		- added translation to TfrmTrayNotifier
	- tray notifier: hide "Answer" button if call is confirmed
	- option to start/pause recording from command line (or browser)
	- added import of Yealink-like XML phonebook
	- added Lua example fetching with curl and loading XML phonebook
	- added option to log only first lines of SIP messages
	- added option to skip encoding number in recording file with base64
	- few other minor fixes and changes

Version 0.1.76
	- added German translation - thanks to Andi Topp (www.comfine.de)
	- added option changing main window layout - call controls in dialpad
	- added dialing combobox sorting order setting: by number/time
	- added option to do not change tray notifier position
	- added new button type: auto answer/DND (depending on SIP code)
	- added luacheck integration to scripting window
	- made SetHandled(0|1) work for "on make call" script
	- added logs with error reasons for calling from command line
	- accepting/processing script from command line (/tsip=SCRIPT=xxx) [opt-in]
	- FIXED: button configuration not being saved after Lua UpdateButtons()
	- restarting UA if needed after updating button settings
	- fixed some of the luacheck warnings from script examples
	- FIXED: UDP transport being used instead of TCP for some calls
	- measuring button configuration read (OutputDebugString at the start) and write times (log)

Version 0.2.00
	- [BREAKING] not all settings are kept when upgrading - please backup tSIP.json and tSIP_buttons.json before updating executable; as there are major changes you might also consider delaying update
	- changed overall application layout - console is now main part of the window, main panel (dialpad, etc.) is on top of it
	- buttons are now not organized in columns, can be moved and resized freely (context menu)
	- two button containers: one small on the main panel ("Redial", etc. in default configuration), holding 15 buttons and large, covering whole window, holding 180 buttons
	- button opening/closing console now changes main window size (hiding/uncovering part of the button container) and changes main panel position (allowing to e.g. "expand" console on the left side of main panel)
	- new button container context menu
	- new simple dialog window for copying button properties
	- background bitmap can be assigned to button container
	- added multiple new button properties:
		- size and position
		- visibility
		- inactivity
		- down/up state
		- positioning for caption lines
		- positioning for image
		- font configuration for two caption lines
		- bevel width + option to use custom, flat bevel
		- state-depending colors for background, font and bevel
	- extended Lua function list, mostly related to new button properties: SetButtonVisible, SetButtonInactive, SetButtonDown, SetButtonImage, SetButtonCaption2
	- optimized button configuration saving (mostly affecting Debug/CodeGuard builds) - saving only properties different than default unless "saveAllSettings" option is used
	- replaced "SpeedDialOnly" setting with set of "HideCallPanel" + "HideMainPanel"
	- call controls panel and Dialpad/Contacts/History panel can be hidden and positioned independently
	- new scripting event: "on programmable button mouse up/down", passing button id as source id
	- Lua: added GetButtonMouseDown(buttonId) function
	- separate background image setting for each button container
	- showing button id and type on button popup menu

Version 0.2.00.4
	- removed button "noIcon" setting
	- added button "labelLeft" setting
	- FIXED: do not use initial button settings ("Redial", etc.) if settings exist (problem related to default settings not being stored in file since 0.2)
	- added new hotkey action type: answer/hangup depending on call state (intended to be used with single button on BT headset)
	- added French translation (thanks to Thierry Pimont)
	- added Russian translation (thanks to https://github.com/homedimon)

Version 0.2.02
	- removed dialpadBackgroundImage - it is not replaced by bitmap for first button container that covers whole dialpad area
	- numeric buttons are now configurable; button container covers whole dialpad area
	- added configuration of dialpad elements other than programmable buttons (hiding, sizes and position)
	- added setting to use ClientWidth/ClientHeight instead of Width/Height for main window
	- added tone generator with Lua GenerateTones(ampl, freq); GenerateTones() takes up to 4 amplitude (as a fraction of full scales) + frequency (Hz) pairs; calling GenerateTones with empty parameter lists stops generator; tone generator is placed before softvol
	- added setting to loop ring wave file without silence period
	- added Lua function: state = GetButtonBlfState(btnId)
	- reduced subscriptions retry times to maximum of 3600 s
	- added Expires configuration for each dialog-info and presence panel/button
    
Version 0.2.03
    - FIXED: missing dialpad keys when upgrading from version < 0.2
    - avoid binding to VirtulBox/VMvare/Hyper-V network interface
    
Version 0.2.03.1
    - FIXED: bug in pl_advance introduced in 0.2.03, affecting RFC2833 DTMF transmission
    
Version 0.2.04
    - added ZRTP support
    - added translation mechanism for contacts, history, contact editor
    - added Spanish translation
    - FIXED: importing numbers #2 and #3 from CSV to contacts
    - added note import when importing contacts from CSV
    - added "SCRIPT_B64=" command line parameters - sometimes it might be easier to encode script with base64 than to escape it for command line
	- increased buffer size for registrar URI, added log if adding account failed

Version 0.2.05
	- added support for TLS and SRTP

Version 0.2.05.3
	- added "SCRIPT_FILE=" command line parameter - starting specified script file from /scripts subfolder
    - use GetProcessImageFileName instead of GetModuleFileNameEx for FindWindowByCaptionAndExeName() Lua function (compatibility with 64-bit OS)
    - FIXED: missing early media audio when SRTP was enabled
	- added vcruntime140.dll to distributed binaries

Version 0.2.06
	- saving last SIP reply code and reply text in call history, can be added to history list hint
	- added Lua GetPreviousCallStatusCode() and GetPreviousCallReplyLine() returning information about last failed call (after this call has ended, e.g. using "on call state" CALL_CLOSED event)
	- added 3 extra returned values to GetBlfState(contactId) function: remote identity URI, remote identity display name, call direction
	- Lua: added contactId = GetContactId(blfUser) function (number to contact id conversion to be used with GetBlfState() function)
	- added new setting: SpeedDial/"Preferred state if multiple dialog elements are received in NOTIFY XML"
	- added separate error codes/texts for opening wave files and opening audio devices
	- call state label shows also local error information like error opening audio device (when call ends)
	- Lua Hangup() takes SIP code and reason text as optional arguments
	- added reason text to auto answer configuration, auto answer/DND button configuration and custom hangup button configuration
	- added hint/tooltip to contact list (numbers + note)
	- showing button ID + description on button editor frame
	- exiting button editing (resizing/moving) with Esc
	- added window with short (very short at the moment) description for each custom Lua function, accessible from Script window / Help

Version 0.2.07
	- FIXED: audio devices configuration was reset after config merge
	- few minor updates to Lua help window
	- log window: added buttons copying all and last 400 lines
	- replying with 200 instead of 415 for NOTIFY with terminated/noresource (less mess in logs when working with FreeSWITCH)
	- FIXED few bugs related to global hotkeys
	- added new main window settings: offset allowing to change window position when switching between "normal" and "expanded" state, e.g. for anchoring window to right side of the desktop
	- FIXED exception when in codec selection list codec was moved below last item list
	- added option to start audio source early (actually opening it twice) - intended to fight with initial audio delay on Mairdi Bluetooth headset when switching profiles

Version 0.2.08
	- FIXED option clearing BLF remote identity on call disconnection
	- changed code responsible for restoring main window and showing tray notification to avoid stealing focus
	- link in "About" window is now configurable and default value can be changed by editing resources
	- refactored managing of settings pages
	- settings pages can now be hidden individually
	- settings (fixed/forced) can now be embedded as a resource, allowing e.g. to prevent some settings from editing by the end user by editing JSON file
	- scripts can now be assigned to hotkeys directly (without previously needed programmable key middleman)
	- added WinAPI keybd_event Lua function (e.g. for simulating Ctrl+C to copy selected text and make call using number from clipboard)
	- FIXED "Message" contact popup menu item for contacts with single number
	- added Lua HideTrayNotifier() function, fixed unused texts from ShowTrayNotifier()
	- Troubleshooting: hints if bitmaps intended for BLF (dialog-info) are left after switching button type to Presence
	- FIXED: button image was always centered vertically regardless of configuration
	- Lua window: added File/New (mostly for convenience when working with kiosk-like GUI missing main menu)
	- button configuration: number setting is not hidden for "Script" button (number may be read by script and then few buttons might use same script)
	- FIXED: if main menu was hidden in settings, it was still visible at startup for a short moment
	- FIXED: incoherent GUI state after making the call that failed immediately due to no network
	- Locking: added separate setting making main window borderless
	- added option (SpeedDial tab) to move main window by dragging button container (for semi-kiosk borderless applications)

Version 0.2.09
	- file format selection for call recording, calls can be now recorder also as Opus/OGG
		- libopusenc.lib project is added
		- Lua StartRecording(): new optional parameter selecting recording format (0 = WAVE, 1 = Opus/OGG)
		- note: selecting very low bitrate for Opus would switch it to mono mode even if recording is configured as stereo
	- updated French translation file - thanks to lyonelf

Version 0.2.10
	- FIXED: possible buffer overrun / crash in call recording, observed (mainly?) when ending the call with L16/48000/1 codec
	- FIXED: confusing missing "Registering" status of startup that should be visible in case of any problems with registration 
	- added human-readable names to network adapters list (binding to network interface)
	- added MessageBox if loading translation from file fails (e.g. due to invalid JSON)
	- added MessageBox if file edit button in contact editor was pressed but file was not specified
	- updated distributed OpenSSL DLLs to version 1.1.1g
	- unified aufile and aufile_mm source, fixing playback of short wave files in aufile_mm
	- renamed Settings "Phones" page to "Plugins / phones" and "WaveIn, WaveOut (2) - experimental" to "WaveIn, WaveOut v2"
	- few other minor changes

Version 0.2.11
	- FIXED: WebRTC AEC was not working for 16 ksps codecs
	- added support for G.711a/u playback as audio source (aufile/aufile_mm)
	- programmable button config window: added missing handling of aufile_mm audio source module
	- call recording: using saturation when recording in mono mode (both sides mixed)
	- added access to call recordings from call history context menu
	- new setting: History / Show record file in hint
	- Help / Troubleshooting: added checking if network interface specified in Settings / Network is missing
	- updated some translations
	- do not lock "Settings" in main menu when UA is (re)starting
		- this was initially added to prevent PortAudio crash when using by two threads at the same time (audio devices were enumerated when settings window was opened), later this problem fixed by adding PortAudioLock
		- this fixes missing reenabling for this menu item for APP_START_FAILED state
	- added configurable audio (noise) gate for TX direction (from local microphone)
	
Version 0.2.12
	- splitting binaries into separate "regular" and "video" versions
	- "audio only" version should be preferred if you don't need video and don't need avformat audio input capabilities
	- video support (moved back from tSIP-video), enabled by compile-time USE_VIDEO switch:
		- separate binaries with some drawbacks
			- LGPL licensing for FFmpeg
			- openh264.dll needs to be downloaded separately from Cisco page due to licensing reasons (download http://ciscobinary.openh264.org/openh264-2.3.1-win32.dll.bz2 and extract it (using e.g. 7-zip), rename openh264-2.3.1-win32.dll to openh264.dll and put it next to application executable)
			- larger size (for this version 13 MB more, heavily depending on options used for FFmpeg compilation)
			- lots of linked third-party code, not tested at the moment for compatibility with Win98/2000/XP or Wine
			- some known issues and limitations, probably more of them unknown
		- video source modules:
			- DirectShow (regular cameras)
			- FFmpeg avformat (common mp4 files with e.g. H.264+AAC, possibly rtsp cameras)
			- colorbar generator: two versions, with and without animation
			- nullvideo (black screen)
		- video output modules:
			- SDL, displaying in separate window or on specified programmable button (note that button sizes/layout are customizable)
			- nullvideo (discarding received video stream)
		- selfview module with picture-in-picture option
		- codecs:
			- H.264 with packetization modes 0 and 1
			- H.263
			- MP4V-ES
		- new programmable button type, switching video source module and device during the call
			- switching between cameras or camera/video file/colorbar generator
			- might be used for video "mute" function, switching to e.g. animated colorbar generator
			- this button type would be visible also in "audio only" build, but would not take effect
		- new Lua function: SwitchVideoSource(module, device)
		- FFmpeg avformat module can be also used as audio input, adding support for e.g.:
			- mp3 files
			- audio from mp4 and other video files
			- internet radio stations (http-based, https is not supported with my current FFmpeg build)
	- "About" window shows whether binary was compiled with or without video support; if video is enabled there are also additional configuration options in settings window 
	- audio source device/file and newly added video source device/file
		- can now be used with relative path (taking precedence) or with absolute path, allowing e.g. to use big mp4 file as video or audio source without copying it to application folder
		- audio/video source device does not have to be file now as avformat accepts also http or rtsp protocols, e.g. internet radio link
	- default configuration: added "ABC", "DEF", "GHI", etc. letters to "DTMF" buttons
	- small change for programmable button labels automatic vertical spacing in situation when button height is smaller than a sum of labels height
	- contacts: locale-aware comparing/sorting using AnsiCompareIC (e.g. L and Ł should be next to each other)
	- winwave2 is now the default audio input module (due to winwave issue with detaching audio device while this device is in use)
	- default configuration: RTP timeout is now enabled with 300 s time
	- incoming call: tSIP now responds with 488 instead of accepting "silent" call when there are no common codecs
	- removed inline definition for C files, hopefully this would help with related compiler issue
	- fixed INT64_MIN/INT64_MAX/UINT64_MAX definitions in TC++ stdint.h (tSIP/_doc folder)

Version 0.2.13
	- fixed distorted audio / incorrect audio timing at the start of the call if using AAC internet radio as audio source
	- fixed crash when name of the file used as avformat source contained non-ASCII characters
	- L16/44100 (and up) no longer should require manual ptime limiting through account settings
	- fixed timing and audio buffer sizing for L16 codecs with high sampling rate, low ptime like L16/48000/2
	- add volume control (Settings / Audio IO) for alerting and ring audio
	- changed start failure handling: faster initial restart, slowing for subsequent errors (better handling of e.g. slow to connect WiFi or detached network cable when starting PC)
	- bunch of minor changes and code cleanup

Version 0.2.14
	- limited maximum auto-restart time (no network) to 600 seconds
	- audio recorder code is now reentrant / capable of handling multiple calls
	- clarified description in windows patching main settings and button settings
	- delayed creation of most of the windows until they are needed
	- fixed position and sizes of dialpad elements (volume trackbars and buttons, transfer edit) if GUI scaling was used
	- fixed call history column sizes changing each run if GUI scaling was used
	- added two extra modes for handling Access-URL: delaying automatic URL opening until call is confirmed
	- added Lua GenerateTones() example
	- added Lua (SIP account) Unregister() and Reregister() functions
	- troubleshooting: added warning if wave file selected as audio source does not exist
	- recognizing "Call completed elsewhere" reason in received CANCEL
		- application tray icon is not changed for these calls like for unanswered calls
		- option to not store calls with this reason in call history
		- new icon in call history for this call type - like for regular call unanswered but grayed out
	- option to show disconnection reason text received with CANCEL in call history

Version 0.2.14.1
	- fixed crash from v0.2.14 when call was disconnected by the other party
	- passing BYE message from handler, potentially allowing to use Reason from it

Version 0.3
	- support for multiple simultaneous calls
		- new button type: LINE
			- more than one button of this type has to be defined to allow more than one call
			- each call if there are multiple calls would be assigned to its own LINE button
			- line buttons are displaying state of assigned calls and are used to switch between calls
			- if no LINE button was defined application should keep backward compatibility (being limited to a single call)
		- new button type: Hangup all calls
		- state of HOLD and MUTE functions is separate for each call
		- new, separate settings page related to multiple calls
			- option (opt-out) to automatically hold/unhold calls when switching between them using LINE buttons
			- option to allow auto answer even if another call is already active
			- option (opt-out) to switch automatically to new call when answering call using tray notifier window
		- calls have now semi-unique identifier, 32-bit unsigned integer with value = 0 being invalid
		- Lua scripting:
			- many Lua functions that previously had empty argument list (e.g. Answer, GetCallState, GetCallPeer, GetCallInitialRxInvite, GetAudioErrorCount), would operate on the current call (if no argument is passed) or call with specified ID
			- added GetCurrentCallUid function (returning ID associated with call that has been assigned to active LINE button or 0)
			- added SetCurrentCallUid function to switch between currently active calls
			- added GetCalls function, returning table of call IDs
			- added Hangup2 function taking call ID as first argument, SIP code and reason text as next arguments
			- added HangupAll function, taking SIP code and reason text as arguments
			- added BlindTransfer2 function taking call ID and transfer target as arguments
			- added AttendedTransfer function, taking two call IDs as arguments
			- added SwitchAudioSource2 function, like SwitchAudioSource but taking call ID as first argument
			- added SwitchAudioPlayer and SwitchAudioPlayer2 functions for completeness
			- added SwitchVideoSource2 function, like SwitchVideoSource but taking call ID as first argument
			- added GenerateTones2 function, taking call ID as first argument
			- added call ID as optional parameter to many other functions
			- call ID is returned as second value from Call function
			- call ID can be read as script source trigger id in "on call state", "on making call" and "on audio error" scripts
			- added example listing current calls in log window
		- separate ring volume setting - used if there is already another call active to make ring more quiet
		- new button type: Attended transfer (simplified, at the moment working only if there are exactly two current calls)
		- new button type: Start conference call using all current calls
		- call hold switches now to "inactive" instead of "sendonly" state
		- removed unused resampling from audio.c, rem resampler replaced with newer version needed by mixminus (conferencing) baresip module
		- if used with video, display output should be configured to used separate window, not button
		- ZRTP is not supported/tested at the moment for multiple calls
	- added name to aubuf, extended aubuf logging
	- added option to copy button properties to multiple buttons from specified range

Version 0.3.1
	- FIXED: in v0.3 call history entry for outgoing call was unnecessary containing full SIP URI is user dialed with just a number/user part
	- FIXED: DTMF reception using scripting was broken in v0.3
	- direct URI dialing is not requiring "sip:" prefix if dialed string contains "@" in the middle or if it looks like a valid quad-dotted decimal IPv4 address
	- Tools menu: added window with current scripts and plugins variables
	- not requiring sip: prefix for common direct IP/URI dialing; for calling and messaging account domain is not appended if dialed string starts with "sip:", contains "@" in the middle or is a valid quad-dotted decimal IPv4
	- reducing number of client transaction retransmission when shutting down application or restarting SIP stack to speed up these operation

Version 0.3.2
	- plugin interface: added SetMute function
	- scripting:
		- added SetMute, ToggleMute, GetMute functions
		- added SetHold, ToggleHold, GetHold functions
		- added GetCallPeerName function
		- fixed multiple-call variants of functions switching audio/video inputs and outputs during the call
		- added devices = GetAudioDevicesList(moduleName, direction) function, returning array/table
		- if GetAudioDevice or GetAudioDevicesList is called and audio devices list was not yet refreshed for the first time (initialized), it is done automatically
		- added ApplicationShow(focused) function
	- added/fixed closing with Esc in few windows			
	- button configuration editor:
		- entered text for caption #1 and caption #2 can be multiline
		- splitted settings into few pages like for main configuration
		- added preview for color selection
		- added preview for "BLF"/dialog/presence bitmaps
	- default button configuration: "basic" column is slightly moved to the right and slightly slimmer
	- default button configuration: added button with voip.ms affiliate link (note that this won't affect existing users)
	- modified / extended button copy dialog
	- removed most of the window size and position restrictions (better multi-monitor support)
	- call state short name (visible on the LINE buttons) and description (longer text in main window) can be translated
	- programmable button context menu: added options to copy to clipboard caption #1 and #2 text (e.g. text set previously by some Lua script or text from user presence status)
	- direct IP dialing is not requiring "sip:" prefix when using IP:PORT as target
	- FIXED issue with volume sliders for audio volume in settings moving slightly to the left each time settings are accepted if configured volume was low due to rounding errors
	- added new configuration window with button container properties; this is replacing two existing items (setting/clearing bitmap) from container popup menu
		- added background color to container configuration (lighter than using bitmap for the same purpose)
	- multiple calls:
		- added new settings to auto-deny incoming call if another call is active
		- "LINE" buttons: using user-configured captions for idle state
		- FIXED minor issue with main call display not refreshed in multiple call setup when there are two incoming calls and first one (from selected one) is disconnected and then incoming again
		- FIXED: each call holds now its own instance of audio file player (ring, ringback, etc.) fixing possible problems with multiple calls

Version 0.3.03
	- FIXED: AV when using "Mute Ring" while no call is active
	- "Mute Ring" button is applied to all current calls
	- FIXED unintentional change at version ~0.3: dialing combobox was not cleared at the end of the call
	- Lua:
		- FIXED: GetCallInitialRxInvite() function
		- added ApplicationHide() function
		- added GetCallUidFromLineButton(buttonId) function - allows to create script buttons associated with specific LINE button
		- added GetButtonHandle(buttonId) function - allows to pass Windows HANDLE to tSIP_mpv.dll plugin
	- few other minor fixes/improvements

Version 0.3.04
	- added new key types to plugin/phone interface (needed for Philips VOIP1511 USB handset support)
		- application toggle ("Skype" key on Philips)
		- mute toggle
		- call answer; it might be weird that it was not added earlier, but previously only cradle hook-off switch was needed
		- call hangup
	- using queue to separate plugin thread from VCL thread when passing events
	- fixed "on recording state" scripting (broken in 0.3)
	- Lua: added GetCallButtonId(callId) function (call id -> assigned button id)
	- removed winwave module (with some issues and obsoleted by winwave2)
		- if anyone still used winwave: transition should be transparent, scripts acccept both module names selecting always winwave2
	- added new button containers
		- on the panel with Answer/Hangup button
		- on the tray notifier window
		- note: popup menus (all together for 4 containers) can be disabled from Settings/Tray Notifier
	- added extra settings for tray notifier window
		- window size
		- hiding/moving standard GUI elements, possibly replacing them altogether with custom ones
	- few minor improvements for button container configuration dialog
	- BREAKING: tray notifier window no longer has background image property - it is replaced by background image of button container that is now placed on tray notifier window
	- added "transparent" configuration for button container background image
	- added "Make or answer the call" and "Answer the current call" button types (though script buttons could be used previously for the same purposes)
	- for button(s) with "Blind transfer" type: target can be set in button configuration, if it is empty - number from the main window, "Transfer to..." is used as previously
	- FIXED: hint/default text for blind transfer target edit was not showing up at startup
	- blind transfer hint in the main window can be translated
	- FIXED re-INVITE handling / updating CLIP/COLP with P-Asserted-Identity, broken in 0.3
	- call is not disconnected on audio error or end of file if SetHandled(1) is called from Lua script, regardless of Calls/DisconnectCallOnAudioError setting

Version 0.3.05
	- added transport selection for outbound proxy
	- FIXED H.264 RTP loss (setting SO_RCVBUF)
	- added Lua SwitchAudioSourceToConfigured(OPTIONAL_callUid) function
	- FIXED hangup and switching audio source for RTP multicast/unicast streaming function (broken in 0.3)

Version 0.3.06
	- FIXED button font style selection, added underline and strikeout effects
	- FIXED auto-answer/DND buttons not being set down after restart
	- using SENDONLY direction for hold
	- video, avformat: fixed vidts overflow for mp3 playback
	- video, avformat: fixed playback of mp3 files with MJPEG cover
	- video: fixed exception when using colorbar generators or nullaudio video source modules

Version 0.3.07
	- BLF + presence: added workaround for FreeSWITCH issue #1532
	- FIXED: applying GUI scaling for tray notifier window
	- Lua:
		- added GetCallDurationFromStart() and GetCallDurationFromConfirmed() functions
		- added winapi.GetAdaptersInfoIp() function
	- skipping empty Supported line (this was crashing Zenitel)
	- fixes related to handling HID headsets, mainly for multiple simultaneous calls
	- added options to hide default Call/Answer and Hangup buttons
	- few other minor fixes/improvements

Version 0.3.08
	- button context menu: added option moving button group (button working as kind of a frame with higher ID buttons inside)
	- moving/resizing buttons:
		- [Enter] accepts current position ([Esc] cancels)
		- arrows can be used to move cursor by 1 pixel
		- moving cursor to previous position when editing starts
		- diplaying position (X, Y) and size (W, H) on the button-like panel shown when editing
		- fixed issue with confirming by left click not working for some positions (e.g. when holding Shift to ignore grid)

Version 0.3.09
	- added Lua GetCallReason() function		
	- added option to disable text messaging (SIP SIMPLE MESSAGE) altogether
	- FIXED full URI recognizing in SIP SIMPLE messages target
	- FIXED Lua GetCallState() returning nil instead of 0 / CALL_STATE_CLOSED if call was not found

Version 0.3.10
	- added Serbian translation (thanks to pedjas)
	- button containers popup menu
		- splitting buttons into groups of 25 each
		- added container name
		- added "Bring button here" option as a new way of arranging buttons, changing button position, parent container and optionally making it visible
	- gzrtp: increased mbuf size if about to run out
	- added remote identity display style configuration for each BLF button, allowing to display both number and name from remote identity
	- BLF remote identity display: extracting CLIP/number from URI
	- improved Lua editor
		- dynamically adding custom tSIP Lua functions as keywoards
		- showing Lua help window when F1 is pressed for custom function
	- added option adding timestamp to each log line
	- added Lua UpdateButton(buttonId, json) function

Version 0.3.11
	- openh264.dll is now directly distributed due to patents expiration in most of the world
	- fixed broken network debug logs if timestamps for logs are enabled
	- removed unused "label" attribute from SDP
	- added Turkish translation (thanks to mahirgul)
	- added redial function to plugin interface - used in Polycom CX300 plugin
	- added MWI (voicemail state) information passing to plugins - allows to control voicemail LED (integrated into [1] button) on Polycom CX300
	- added VOICEMAIL key type to plugin interface, calling number from the first one found MWI key - used in Polycom CX300 plugin when button [1] is pressed long
	- MWI button editor: main number is shown, BLF page is hidden
	- added Lua Redial() function
	- increased default size of script editor window
	- few other minor changes

Version 0.3.12
	- BREAKING: programmable buttons positions and sizes are now affected by GUI scaling
	- added font scaling for few elements of call panel
	- fixed programmable buttons moving and resizing when GUI scaling is used
	- added custom popup menus to dialing combobox and transfer edit
	- updated speex to 1.2.1 / git 2026.01.28
	- added MESSAGE and UPDATE to "Allowed" methods
	- handling incoming UPDATE, using PAI to update call info
	- fixed possible double "transport" param being added to dialed URI (one from user, one from account settings)
	- minor fixes to dialing combobox filling from history: duplicated content after updating and possibly wrong order when sorting by time
	- added Network / "Do not bind to IP" setting
	- fixed not working button selecting file for video source switching function in button editor

Version 0.3.13
	- atomic (more resilient to sudden power loss) configuration updating (main + buttons)
	- removed startup logs from registering codecs and modules
	- fixed off-by-one error when reading command line parameters
	- fixed missing profile path use when updating button container configuration
	- fixed issue with contacts and history filtering with matching when using different case characters from non-ASCII set (now: using AnsiUpperCase)
	- Lua: added FileExists(fileName) function (VCL equivalent) 
	- Lua: added GetCallStateName(state), GetCallStateDescription(state), GetCallStateTranslatedName(state), GetCallStateTranslatedDescription(state) helper functions
	- Lua editor: changed brace highlighting colors to make it more clear
	- button editor: button types are now sorted by name, alphabetically
	- Lua error message shows now more context: event type name and id
	- Lua: more strict argument type checking for integer arguments of functions like SetButtonCaption
	- Lua: added GetExecSourceTypeName(optional_sourceType) function
	- added names + descriptions for registration states, with translation
	- Lua: added GetRegStateName(state), GetRegStateDescription(state), GetRegStateTranslatedName(state), GetRegStateTranslatedDescription(state) helper functions for registration states
	- fixed tab order in multiple windows

Version 0.3.14
	- avformat module: added codec names and long names if codec opening failed
	- video configuration window: fixed issue with open dialog not showing up when url was entered in source edit field
	- Lua:
		- added CheckSoftphoneVideoSupport() function - checking if softphone was built with video support
		- added SleepWithCheckBreak function as alias to Sleep; returned value on user break is now consistent with CheckBreak function allowing to write some loops with delays in a more concise way
		- added script example switching periodically audio source between few internet radio stations (for softphone version with video/avformat) - mostly to have few radio links available at convenience
		- added example sending PUBLISH with "billion laughts" body
		- added example sending PUBLISH with note
		- Lua editor: use /scripts subfolder as default for open/save dialogs
	- added new action types for SPEED_DIAL, BLF and PRESENCE buttons during confirmed call
		- making other call (switching to other line), possibly as a start of attended transfer or conference
		- blind transfer if Ctrl key is not pressed, making another call if Ctrl is pressed (possibly for consultation, attended transfer or conference)
	- height of main panel and call controls are now configurable; example showing how to add LINE buttons to call controls panel would be added
	- fixed some minor inconsistencies when switching main window layout (call controls separated or inside of dialpad) without restarting
	- new button editor window, arranging buttons from specified range in a regular grid
	- button properties copy dialog: "Copy" button applies new settings without closing dialog, similar to new dialog for arranging grid

Version 0.3.15
	- not updating CLIP on reINVITE if user part of the URI was not changed
	- using Display.bUserOnlyClip setting also for call history
	- added setting for incoming call answer timeout (previously and current default: 120 s)
	- FIXED: possible double (or more) script execution if long running script was triggered from command line and registration was used
	- aufile (wave file as audio source): accepting also stereo files for mono calls (downmixing)
	- added messages (SIMPLE) history, saved per contact to NDJSON files
	- added new Lua scripting event, triggered on incoming SIP (SIMPLE) MESSAGE
	- added function exporting contacts to CSV
	- Lua window: added functions exporting Lua functions description and examples to HTML
	- added transport selection for RTSP video (audio?) source
	- Lua: added SetApplicationExitCode(value) function
	- added Lua function sending custom messages within call context with Lua example sending INFO hook-flash
	- added "Resubscribe" button and Lua function (restarting presence + dialog-info subscriptions)
	- added setting for call history size limit
	- removed tray notifier window "priming"/flashing at the startup
	- timestamp is removed from log lines with RX/TX of SIP messages; it is now recommended to turn on log timestamps in logging configuration and this is now default setting
	- custom ring files can be assigned to contacts from phonebook
	- added WASAPI audio module (input and output; can use loopback/output device as audio source)
	- multiple minor fixes

Version 0.4 highlights:
	- multiple SIP accounts registered and used at the same time:
		- account assigned to call, message, contact, button
		- ACCOUNT button(s) to switch the current account
	- plugin interface v2 (separate from v1, which is unchanged):
		- JSON call events
		- thread-safe calls to tSIP
		- MCP server plugin for AI clients (tools, optional settings and button configuration behind allowConfigModification)
	- video recording (experimental): received video saved as raw H.264 next to the audio recording; MP4 only if the FFmpeg build includes the mp4 muxer
	- volume sliders with audio level meters (mic: TX, speaker: RX), colors configurable on Dialpad settings
	- sidetone, per-call audio device switching and WAV file playback as call audio source
	- settings:
		- filter box
		- option to force stereo recording for Opus at low bitrates
		- automatic start at Windows login
	- log window:
		- level filter
		- text filter/search
		- list and text views
		- opening and filtering old log files
		- coloring depending on level (configurable)
	- Tools / Publish presence: SIP PUBLISH presence (open / closed with note) to the current account or all accounts with PUBLISH enabled
	- video selfview: window can be shown on a programmable button instead of a separate window (when picture-in-picture is off)
	- bunch of fixes

Version 0.4 detailed changelog:
	- Dialpad settings: volume slider colors (meter low / mid / high, peak marker, track, thumb) configurable, with default colors
	- volume sliders: peak marker hidden at silence; slider background follows the parent panel; direction: Min at the top, as before
	- plugin interface v2: GetSettings / SetSettings host methods (tSIP.json, merged patch, secrets returned as ***, changed sections and restartRequired reported)
	- plugin interface v2: GetButtonSettings / SetButtonSettings host methods (one button by number, saved to buttons file, same validation and refresh as the button editor; UA restart not done automatically)
	- settings: JSON of all settings is built by Settings::ToJson(); Write() saves the same content as before
	- video recording: audio-only call logs an info line instead of a start error when raw video recording is enabled
	- avcodec: "decoder waiting for keyframe" logged once per wait instead of for every frame
	- avformat: "no audio pts" warning removed (logged for every packet of streams without timestamps)
	- volume sliders with audio level meters as background (mic: TX, speaker: RX), fast peak and slow RMS, logarithmic scale; show levels of the current call; colors configurable on Dialpad settings page
	- multiple SIP accounts registered and used at the same time
		- settings: account selector with add / remove, "Account enabled" and optional account name; audio codecs configured per account on account page (with collapsible extra settings, ptime moved to basic settings); Opus settings as top-level page; video codecs page with account selector
		- current account (used by default for outgoing calls and messages) saved on exit; status bar shows registration state of current account, status bar hint shows state of all accounts; tray error icon if any account failed to register
		- current account can be changed with ACCOUNT button, tray menu ("Account" submenu), click on status bar, hotkey actions "account #" and "next account", Lua and plugins
		- phonebook: optional account per contact (contact editor), used for calls to this contact if call does not specify account; SPEED_DIAL button: optional account
		- incoming text messages: account that received the message is used for reply (shown in message window caption if multiple accounts are configured)
		- new ACCOUNT button type: switching current account, showing registration state of the account
		- incoming call: account that received the call shown in call state and tray notifier (if multiple accounts are enabled); stored in call history, redial / call back from history use the same account
		- BLF, PRESENCE, MWI buttons: optional account assignment (subscriptions / calls using that account); AUTO_ANSWER_DND button: optional account (DND for single account), by default global as before; account selection is shown only if there is more than one account
		- Lua: GetAccountCount, GetCurrentAccount, SetCurrentAccount, GetAccountUserName, GetCallAccountId; optional account id argument for Call, SendCustomRequest, SendTextMessage, GetRegistrationState; GetExecSourceId() returns account id in "on registration state" and "on SIMPLE message RX" scripts
		- plugin interface v2: optional accountId for Call, SendMessage, SendCustomRequest; accountId in call info and history; GetRegistration lists all configured accounts; SetCurrentAccount method
	- added options to use compact SIP header names in outgoing messages (Network settings): for RFC 3261 headers and, separately, for extension headers (Event, Allow-Events, Refer-To, Referred-By, Session-Expires)
	- FIXED: incoming SIP message was dropped if optional Access-URL, Reason or P-Asserted-Identity header could not be decoded
	- FIXED: possible heap overflow when parsing XML (presence, dialog-info) with malformed short special tags
	- FIXED: possible buffer overflow in G.722 decoder (large RTP packet)
	- FIXED: possible out of bounds read when parsing multipart SDP with adjacent boundaries
	- FIXED: presence: NOTIFY without body for pending/active subscription was rejected with 415
	- FIXED: BLF (dialog-info): NOTIFY without body for pending/active subscription was rejected with 415 (server could terminate subscription)
	- FIXED: call recording: possible missing fragments of transmitted audio, clock skew compensation between audio input and output was not working
	- FIXED: out-of-dialog REFER without Refer-To header was not answered (400 reply was not sent)
	- HTTP query (Contacts settings): new tags for URL, in addition to [number] (issue #64), e.g. https://www.example.com/newcall?caller=[number]&callername=[name]
		- [name]: name as displayed in main window - name from phonebook if number is found there, otherwise SIP display name (or P-Asserted-Identity display name, depending on Display settings)
		- [sip_name]: SIP (or P-Asserted-Identity) display name only, as received with the call
		- [phonebook_name]: name from phonebook only, empty if number is not found in phonebook
		- names are passed URL-encoded, as UTF-8; empty name gives empty parameter value
		- tags work for automatic queries (incoming call), for HTTP query button (last incoming call) and for history context menu
	- FIXED: video: picture-in-picture selfview was leaving distorted "echo" traces in received video (selfview was drawn into decoder reference picture)
	- added option to run tSIP automatically at Windows login (General settings; can be combined with "Start minimized to tray")
		- uses per-user Run registry key (no administrator rights needed), entry is named after executable, so copies with different executable names have separate entries
		- registration is updated at startup and on settings change, also if executable was moved
	- FIXED video data loss in TX direction; increased socket buffers for both audio and video in both directions, matching baresip
	- log window: level filter, text search (with match case), list view and text view (choice saved), colored lines, text view background color, More... area (state saved), memo with the full text of selected list rows
	- log window: open an old log file to view and filter it (live refresh stops while a file is shown); Live button returns to the running log
	- log file: lines are written as "<level> <day> <HH:MM:SS.mmm> <text>" (as read by VLViewer), without doubled CR; module name is not written
	- log window: timer does not draw while the window is hidden; get_log (MCP) and GetLogLines (Lua) read the log history
	- logging: timestamps always enabled (option removed); warnings about normal events (encoder / decoder selection, keyframe wait, missing pts, ICE not used by peer, no UA for presence subscriptions, certificate import summary) are info
	- network debug lines at startup are logged one entry per line; SIP RX / TX traces have their own log level
	- FIXED: lines of baresip UA output (user@host prefix and message) could be split by a line from another thread in the log
	- FIXED: Lua editor did not accept non-ASCII characters typed with the keyboard layout (AltGr letters, e.g. Polish)
	- Tools / Publish presence: SIP PUBLISH (presence open / closed with note) to the current account or to all accounts with PUBLISH enabled; PUBLISH flag per account (account page); last note is saved and pre-filled
	- video: selfview window can be put on a programmable button (display parent of selfview, when picture-in-picture is off)
	- button editor: caption follows the selected type while the caption is empty or still the default caption of the previous type
	- Dialpad settings: default volume slider position and width match their reset buttons
	- plugins:
		- added plugin interface v2 (see _doc/plugin_interface_v2.md, tSIP_plugin_v2.h); existing (v1) plugin interface is kept unchanged - v1 plugins should keep working without rebuilding
			- single export tSipPluginInit, function tables with size field (append-only, compatible in both directions)
			- JSON events: call_state (with call UID), registration, mwi
			- generic Invoke calls, usable also from plugin threads (marshalled to main thread): GetAppInfo, GetCalls, GetRegistration, GetHistory, SearchContacts, Call (with optional extra INVITE headers), Answer, Hangup, Hold, Mute, Transfer, SendDtmf, StartRecording, SendMessage, GetMessages, ListAudioDevices, SetAudioInput, SetAudioOutput, PlayAudioFile, GetCallAudioState (incl. received audio level), GetCallInvite (full text of initial received INVITE), SendCustomRequest / GetCustomRequest / DeleteCustomRequest (custom SIP requests, out-of-dialog or within call), Sidetone, RunScript, RestartPlugin
			- direct thread-safe access to variables and queues shared with Lua
			- synchronous RunScript returns script return values, print() output and Lua execution error (instead of modal error dialog blocking main thread); Invoke may return error details ({"error":...})
			- Invoke calls from plugin threads are cancelled while plugin is being stopped (no GUI freeze when plugin joins its threads in Stop())
		- MCP server plugin (separate project, tSIP-plugin-MCP, uses interface v2): AI agents / MCP clients can control calls, read history and contacts, send messages and custom SIP requests, switch audio devices and play WAV files; confirmation and number / tool / header / SIP method restrictions are configurable
		- added "Plugin settings..." button to plugin list (Settings / Plugins), showing settings window of active plugin (v1: optional ShowSettings export, v2: ShowSettings)
		- requests queued by plugins (scripts, keys etc.) are processed faster - all pending requests at once and without waiting for the next poll timer tick
		- FIXED possible deadlock when plugin was deactivated or tSIP was closing while plugin thread was calling tSIP functions (Invoke, RunScriptAsync, SetVariable etc.)
	- scripting: added SetCallExtraHeaderLines() / GetCallExtraHeaderLines() - per-call extra header lines for INVITE (e.g. set in "on making call" script), added after lines from settings
	- Lua SendCustomRequest / SendCustomCallRequest: end of header section in extraHeaderLines is optional now - if missing, empty line (and "Content-Length: 0" if there is no Content-Length) is added; previously such request was not decodable by receiver; extraHeaderLines with own end of headers / body is sent unchanged
	- FIXED timer (jiffies) overflow after ~10.7 days of system uptime (performance counter value multiplied before division), possibly breaking timers and audio timing on long running systems
	- calls: end of audio (WAV) file used as call audio source is distinguished from audio device error - separate setting "Disconnect call at end of audio file" (initialized from previous single setting); file played by plugin (PlayAudioFile) never disconnects call
	- audio: added sidetone (transmitted audio mixed into local playback, e.g. to hear played WAV file or radio input), controlled per call: Lua SetSidetone/GetSidetone, plugin interface v2 Sidetone method; sidetone is not recorded and is processed before AEC
	- scripting: Help menu item "Export custom Lua functions and examples to Markdown" (single .md file with functions and built-in examples)
	- Lua HTML exports (custom functions, examples) and Markdown export: tSIP version in the page title
	- Lua examples: radio station switching uses sidetone (50%), turned off when script is stopped; phonebook import check fixed (result 0 is success); call state example shows source ID
	- multiple accounts:
		- removing an account updates buttons and phonebook contacts assigned to it or to accounts after it (Yes / No / Cancel dialog, changes applied on Apply)
		- troubleshooting: duplicated contact user check lists each affected account once; empty contact user is compared as user name (as at runtime)
	- BLF and PRESENCE buttons: changing caption, position, colors or other appearance settings no longer restarts the UA; restart only when type, number, account or expires changes (adding or removing such buttons still restarts)
	- video recording (experimental): received video of a call can be saved as raw H.264 (Annex-B elementary stream, .h264) from the first keyframe
		- Settings / Recording: "Record received video of the call" (saved with the same base name as the audio recording, in the same folder); shown only in builds with video support
		- Lua: StartVideoRawDump(callUid), StopVideoRawDump(), IsVideoRawDumpActive(); file name follows audio recording naming
		- the video file stops when the call ends; only one video recording runs at a time
		- baresip: avcodec_h264_set_au_dump() hook for complete received access units, video_dec_state() accessor
	- video recording: MP4 output added as second format (experimental, not working with the bundled FFmpeg DLLs - the MP4 muxer is missing there; raw H.264 is the working format)
	- Lua: GetLogLines([lines]) returns the last lines of the log window (default 50, max 1000)
	- video recording: MP4 option is shown and used only if the FFmpeg libraries in use include the MP4 output format; otherwise only H.264 raw is offered
	- video recording: received video of a call is saved next to the audio recording (same folder and base name, extension .h264); recordings folder and naming shared by audio and video (RecordingFile)
	- video recording: MP4 is offered and used only when the FFmpeg libraries in use include the mp4 format; otherwise recording uses H.264 raw (also for a stale saved MP4 setting)
	- calls: when the other call ends and only one call is on hold (no call active or ringing), the held call is resumed
	- ACCOUNT buttons show the registration state as second caption
	- button editor: a new button changed from Disabled gets a default caption for its type if the caption is empty (Button::DefaultCaption)
	- recording: new option "Keep stereo in Opus recordings at low bitrates" (Opus encoder otherwise mixes stereo to mono below about 30 kbit/s); explained on the settings page
	- FIXED: avformat read thread could use the audio source after it was closed (sample rate lookup without lock)

Version 0.4.1
	- FIXED possible crash in v0.4 (related to the VU meters) when closing the application during an active call
	- ptime:
		- attribute is sent only when the account ptime is other than 20 ms and no offered codec needs a shorter packet time (L16 with high sampling rate); fixes interoperability with pjsip for e.g. L16/44100
		- using peer ptime or account ptime, limited per codec (L16); the limit no longer stays after the codec changes
		- ptime moved to account extra settings - typically it should not be needed anymore
	- call history: refreshing descriptions after contact editing
	- keeping codec sort order when moving back from "enabled" to "available" list
	- default programmable buttons configuration: rarely used FLASH button replaced with Mute
	- audio: filters (AEC, preprocessor, recorder, volume) are rebuilt after a mid-call sample rate change (possibly distorted audio after re-INVITE, e.g. PCMA -> G722)
	- audio: restarting a sample rate change (AEC encoder and decoder state stay paired)
	- troubleshooting: warning if a selected audio device (input, output, ring, alert, intercom) is not present
	- settings: option to aggresively keep the main window in foreground for kiosk applications
	- settings: option to disable the SIP user agent for kiosk applications without VoIP
	- SIP: opt-in presence and dialog (BLF) servers (peer-to-peer mode), useful if PABX is not providing this feature or e.g. does not support BLF remote identity; configurable remote identity (none / SIP URI / URI and name / P-Asserted-Identity); allowed subscriber addresses (default: local networks; "registrar" = own SIP server can be added)
	- settings: new "SIP" page grouping some previous settings and options for presence/dialog servers
	- dialog-info subscriber: state "trying" is handled like "early"
	- settings: "SIP account, codecs" page is selected when the settings window is shown for the first time
	- user agent command and callback queues: items dropped on queue full are logged (once, and their number when the queue has space again)
	- plugin interface v1: new optional export SetCallbackSetKeepForeground (plugin can suspend "keep in foreground" while it shows its own window)
	- RTP summary of the call (packets, bytes, loss and jitter from RTCP, jitter buffer and audio buffer events, transmit pacing: packets sent too early / too late, longest gap) is logged at the end of the call, stored in call history and optionally shown in history hint (new option "Show RTP summary in hint")
	- re: TLS server certificate is now verified against the IP address when the SIP server is given as an IP literal (previously any certificate issued by a trusted CA was accepted; upstream GHSA-7h33-mhw5-7pwr), the certificate must contain the IP address in subjectAltName; Troubleshooting: warning for TLS accounts with server given as IP address, log explains IP address / host name mismatch of the server certificate	
	- FIXED: ZRTP: encryption state was not assigned to the call (GetZrtpState returned nothing and the "on encryption state" script was not run); GetZrtpState() also returns call UID (in "on encryption state" script, called without argument, it uses the call of the ZRTP session passed as GetExecSourceId()); verifying / unverifying SAS applies to the current call instead of the first ZRTP session
	- FIXED: restarting or stopping the user agent could take minutes when SIP transactions were pending (e.g. final NOTIFY to unreachable subscribers); stop is forced after 5 s; subscriptions to the presence / dialog servers are terminated when the user agent stops (they kept the SIP stack alive until they expired)
	- FIXED: volume meters stopped working and sidetone was switched off (reset to default level) after the codec or sample rate changed during a call (re-INVITE); meter id and sidetone settings are now kept in the audio object and taken over by the rebuilt filters, also when sidetone is set before the filters exist
	- FIXED: presence PUBLISH: unpublish (Expires 0) on exit was queued after the user agent had already stopped and was never sent; after a failure (timeout, error response) the next attempt came only after about 50 minutes, now retried after 30 s doubling up to 5 min (412 stale SIP-ETag at once, without SIP-If-Match); no refresh or retry is started while the previous request waits for its reply; possible crash when the account was removed by changing settings; PUBLISH of an account without user agent (disabled / failed to start) was sent using another account's user agent and credentials; elapsed time handles the 49.7 day tick counter wraparound
	- FIXED: a call put on hold on purpose (button, script, plugin) was resumed automatically when another call ended; only calls held automatically when switching between calls are resumed, and only if "auto hold when switching calls" is enabled
	- FIXED: plugin interface: Invoke() (v2) that returned timeout or was cancelled when the plugin was stopped could still be executed later by the main thread (call placed, settings changed) although the plugin was told it failed - such requests are now dropped, and a request already being executed is waited for (not when the plugin is stopping); possible GUI freeze (until Invoke timeout) when a plugin thread called the connection state callback or AddTrayMenuItem while the main thread was inside plugin code - connection state from plugin threads is handled in the main thread, plugin event notifications (OnEvent) are called without the instances mutex held; Invoke("Call") did not return the error text of invalid parameters; embedded NUL characters in DTMF digits and header names are rejected; SetSettings() rejected because of an invalid value left the settings before that value changed in memory; GetNumberDescription (v1) called from a plugin thread read the contact list without synchronization (possible crash when the list was reloaded or edited) - it is handled by the main thread now; tray menu items added by a plugin were not freed when the plugin was disconnected or restarted (added again with every restart)
	- FIXED: presence and dialog servers: possible crash when a NOTIFY failed and closed the subscription while subscribers were being notified (list was modified during iteration)
	- FIXED: answering a call that had been cancelled by the caller in the meantime (answer command still queued, e.g. auto answer) answered another ringing call
	- FIXED: plugin interface v2: SetSettings with the settings returned by GetSettings replaced account passwords with "***" (secrets inside arrays were not recognized); arrays are now merged element by element
	- FIXED: contacts file: written through a temporary file with backup (an interrupted write could leave it empty); a file that cannot be read (damaged, edited with an error) no longer empties the phone book in memory, so it is not saved over; the backup is used if the file is not valid; the call history file is written and read in the same way
	- FIXED: closing the application: callbacks, call scripts and timers were still processed while the user agent was stopping (after history and settings had been saved), which could run scripts after they were stopped or handle a call twice; calls active when the application was closed were not stored in history
	- FIXED: rejected incoming calls (no free LINE button, DND auto-reject, second call auto-deny) were stored in history as outgoing calls, some with an empty number, and so appeared in the dial list and redial; an auto-denied second call could also be answered by the auto answer logic
	- FIXED: possible crash when the contacts file was changed (reloaded by the file change check) while the contact editor was open: the editor now works on a copy and the contact is found again after it is closed
	- FIXED: call recording with the custom recording directory selected but not set caused an exception (now not recorded, logged); wrong log message about plugin DLL interface version mismatch
	- FIXED: command line / tsip: link: malformed percent sequence ("%" not followed by two hexadecimal digits) was decoded to a random character; it is now left as it is
	- FIXED: possible crash when the user agent was restarted (settings changed) or the application closed: the list of calls and the paging transmitter are now handled only by the user agent thread; hanging up a call also stopped an active paging transmission; incoming calls could be added to the call list while a LINE button was being assigned
	- FIXED: registration state at start was reported for a non-existing account (the user agent was not known yet); a message that could not be sent at all (e.g. account without user agent) was shown as being sent forever
	- FIXED: scripts: an exception thrown by a function called from a script (e.g. clipboard used by other program) left a dangling entry in the list of running scripts and made the script window wait forever when closed; FindWindowByCaptionAndExeName() blocked the whole application when another application was hung
	- FIXED: main settings file with a value of a wrong type (edited by hand) prevented the application from starting; the backup file (settings saved before) is used then, if it is not usable either it is handled like an invalid file (message, configuration not overwritten)

Version 0.4.2
	- plugin interface:
		- plugins can add their own page to the main window (next to Dialpad/Contacts/History): Invoke AddMainPage / RemoveMainPage / SelectMainPage and event main_page, v1: optional exports SetCallbackAddMainPage and SetCallbackRemoveMainPage
		- v2: SendMessage with "open": true only opens the message window of the target (text optional, nothing is sent)
		- v2: GetPresence method and "presence" event (presence published by the user in the PUBLISH window)
		- v2: optional export tSipPluginAutoload - the plugin is enabled when it is found in the phone directory for the first time (offered once, the user can disable it later)
		- v2: plugins (like LDAP) can now be used to resolve caller/callee name
		- v2: add SetAutoAnswer and AttendedTransfer functions
	- new plugins:
		- Neighbours: adds page to main window, show list of other similar sofphones in LAN, compatible also with Blink softphone
		- MQTT publisher
		- LDAP phonebook
		- CardDAV phonebook (reading + writing)
		- WinPresence (automatic DND)
		- REST interface
		- TTS based on sherpa-onnx
	- presence published with PUBLISH:
		- status, note and accounts are restored after restart: published again at start (it is still unpublished on exit); plugins read it with GetPresence
		- Publish dialog: "Unpublish" removes the presence (and it is not published again after restart)
	- added nicer text descriptions for WSA errors like 10060 (TCP connection timeout), 10061 (TCP connection refused)

Version 0.4.3
	- RTP streaming (paging TX) streams are treated as a subtype of call:
		- multiple streams can run at the same time, each one uses a LINE button (single-call configuration without LINE buttons: one call or stream)
		- stream can be selected with its LINE button, hung up, muted and its audio source can be changed like for a call
		- streaming can be started during a call and calls can be received / made during streaming (an incoming call was rejected with 486 before)
		- streams are added to call history (marked as stream; not used for redial, dial combobox list, HTTP query / phonebook / message from history)
		- incoming call becomes current call when current LINE is a stream (answer / talk / OK keys act on the call); stream ending does not change hold / mute buttons and tray notifier of calls
		- dialpad / keyboard digits go to number edit when current LINE is a stream (no DTMF for stream); BLF / speed dial buttons make a call as when idle
		- Hangup button without selected call stops the stream only in single-call configuration (with LINE buttons: select LINE of the stream)
		- target (address:port, port 1...65535) and ptime (10...120) are checked before stream is started (buttons, scripts, plugins)
		- Lua: StreamStart(target, file, codec, ptime) -> status, uid; IsCallStream(uid)
	- plugin interface:
		- v2: PagingTx method (start RTP streaming to unicast / multicast address from WAV file or audio input) -> {"uid", "file"}, stream is stopped with Hangup; "stream" field in GetCalls, call_state event and GetHistory; paging_tx_state event
		- v1: OnPagingTx (phone plugins) is no longer refused while a call or another stream is active if there is a free LINE button (single-call configuration: still refused); calling OnPagingTx again starts another stream instead of being refused
		- FIXED: every v2 plugin was treated as name provider, even without capabilities.nameProvider in its metadata
	- FIXED: WAV file with sample rate that is not a multiple of codec rate (e.g. 11025, 22050, 44100 Hz) used as audio source (call, RTP streaming): assertion failed in aufile.c (debug build) / slightly wrong timing (release build); stereo WAV with resampling: buffer overflow
	- FIXED: RTP streaming: stream could not be stopped if its audio source failed already while starting
	- FIXED: settings patch / partial update without "Accounts" section removed all accounts except the first one
	- button container configuration: option to shape window from the background bitmap, for main container (borderless main window) and tray notifier container (notifier gets borderless)
	- translations: added missing texts (registration and call states, account related texts, call history details) in all languages
	- SIP authentication: added SHA-256 digest algorithm (RFC 8760), ported from upstream libre
	- new plugins:
		- Announcements: playing RTP streams according to schedule (examples for school bells and shop)
		- RmlUi: replacing completely GUI
*/

