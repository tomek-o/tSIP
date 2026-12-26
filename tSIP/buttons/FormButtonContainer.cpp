//---------------------------------------------------------------------------

#include <vcl.h>
#pragma hdrstop

#include "FormButtonContainer.h"
#include "FormButtonContainerConf.h"
#include "ProgrammableButton.h"
#include "ProgrammableButtons.h"
#include "ButtonContainers.h"
#include "SpeedDialStatus.h"
#include "Settings.h"
#include "Paths.h"
#include "UaMain.h"
#include "Log.h"
#include <algorithm>
#include <memory>
#include <utility>
#include <vector>
//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
TfrmButtonContainer *frmButtonContainer;

namespace
{
	bool IsShiftPressed(void)
	{
		int res = GetAsyncKeyState(VK_SHIFT);
		if (res & 0x8000)
			return true;
		return false;
	}
}

//---------------------------------------------------------------------------
__fastcall TfrmButtonContainer::TfrmButtonContainer(TComponent* Owner,
	ProgrammableButtons &buttons,
	unsigned int containerId,
	bool moveParentControlsToSelf,
	int width, int height, int scalingPercentage,
	CallbackSetKeepForeground callbackSetKeepForeground,
	bool showStatus, int statusPanelHeight, bool hideEmptyStatus)
	:
	TForm(Owner),
	containerId(containerId),
	callbackSetKeepForeground(callbackSetKeepForeground),
	scalingPercentage(scalingPercentage),
	showStatus(showStatus),
	hideEmptyStatus(hideEmptyStatus),
	editedPanelId(0),
	shapeApplied(false),
	borderRemoved(false),
	buttons(buttons)
{
	assert(callbackSetKeepForeground);
	if (width > 0)
	{
		this->Width = width;
	}
	if (height > 0)
	{
    	this->Height = height;
	}
	useContextMenu = appSettings.frmMain.bSpeedDialPopupMenu;

	if (useContextMenu == false)
	{
		panelMain->PopupMenu = NULL;
	}

	pnlStatus->Visible = showStatus && !hideEmptyStatus;
	pnlStatus->Height = statusPanelHeight;

	speedDialStatus.addObserver(*this);

	if (moveParentControlsToSelf)
	{
		TWinControl *parent = dynamic_cast<TWinControl*>(Owner);
		if (parent)
		{
			// move parent child controls onto self
			std::vector<TControl*> controls;
			for (int i = 0; i < parent->ControlCount; i++)
			{
				TControl *control = parent->Controls[i];
				if (control != this)
				{
					controls.push_back(control);
				}
			}
			for (unsigned int i=0; i<controls.size(); i++)
			{
				TControl *control = controls[i];
				control->Parent = panelMain;
				//control->Visible = true;
				//control->BringToFront();
			}
		}
	}

	panelMain->DoubleBuffered = true;

	if (containerId == BUTTON_CONTAINER_MAIN || containerId == BUTTON_CONTAINER_TRAY_NOTIFIER)
	{
		OnResize = ContainerResize;
	}
}

void __fastcall TfrmButtonContainer::ContainerResize(TObject *Sender)
{
	UpdateWindowShape();
}

/** Pixels of the (stretched) background bitmap with color of its left-top pixel are cut out of the
	main window. The region is built with one call and only if something has changed.
*/
void TfrmButtonContainer::UpdateWindowShape(void)
{
	const bool isMain = (containerId == BUTTON_CONTAINER_MAIN);
	const bool isTray = (containerId == BUTTON_CONTAINER_TRAY_NOTIFIER);
	TForm *form = dynamic_cast<TForm*>(Owner);
	if ((!isMain && !isTray) || form == NULL)
		return;

	Graphics::TBitmap *source = NULL;
	if (imgBackground->Picture->Graphic && !imgBackground->Picture->Graphic->Empty)
		source = dynamic_cast<Graphics::TBitmap*>(imgBackground->Picture->Graphic);
	const bool wanted = appSettings.buttonContainers[containerId].windowShapeFromBackground && source;
	if (isTray && wanted != borderRemoved)
	{
		// border style change recreates the window (hidden by VCL: notifier is shown with WinAPI)
		const bool visible = IsWindowVisible(form->Handle);
		borderRemoved = wanted;
		form->BorderStyle = wanted ? bsNone : bsToolWindow;
		if (visible)
			ShowWindow(form->Handle, SW_SHOWNOACTIVATE);
	}
	const int width = imgBackground->Width;
	const int height = imgBackground->Height;
	const bool enabled = wanted && width > 0 && height > 0 &&
		form->BorderStyle == bsNone && form->WindowState != wsMaximized &&
		!(isMain && appSettings.frmMain.bKioskMode);
	HWND hWnd = form->Handle;
	if (!enabled)
	{
		if (shapeApplied)
		{
			SetWindowRgn(hWnd, NULL, TRUE);
			shapeApplied = false;
		}
		return;
	}

	RECT wnd;
	GetWindowRect(hWnd, &wnd);
	const TPoint origin = imgBackground->ClientToScreen(Point(0, 0));
	const int left = origin.x - wnd.left;
	const int top = origin.y - wnd.top;
	const int wndWidth = wnd.right - wnd.left;
	const int wndHeight = wnd.bottom - wnd.top;

	AnsiString key;
	key.sprintf("%p %d %d %d %d %d %d %s", hWnd, left, top, width, height, wndWidth, wndHeight, lastImage.c_str());
	// region is lost when window handle is recreated (e.g. border style change)
	HRGN current = CreateRectRgn(0, 0, 0, 0);
	const bool hasRegion = (GetWindowRgn(hWnd, current) != ERROR);
	DeleteObject(current);
	if (shapeApplied && key == shapeKey && hasRegion)
		return;

	// the same stretching as used by TImage, without color mixing
	std::auto_ptr<Graphics::TBitmap> bmp(new Graphics::TBitmap());
	bmp->PixelFormat = pf32bit;
	bmp->Width = width;
	bmp->Height = height;
	SetStretchBltMode(bmp->Canvas->Handle, COLORONCOLOR);
	StretchBlt(bmp->Canvas->Handle, 0, 0, width, height,
		source->Canvas->Handle, 0, 0, source->Width, source->Height, SRCCOPY);

	// opaque runs of pixels; identical consecutive rows are merged into one band of rectangles
	std::vector<RECT> rects;
	std::vector<std::pair<int, int> > runs, bandRuns;
	int bandTop = 0;
	unsigned int transparent = 0;
	for (int y = 0; y <= height; y++)
	{
		runs.clear();
		if (y < height)
		{
			const unsigned int *row = static_cast<const unsigned int*>(bmp->ScanLine[y]);
			if (y == 0)
				transparent = row[0] & 0x00FFFFFF;
			int start = -1;
			for (int x = 0; x <= width; x++)
			{
				const bool opaque = (x < width) && ((row[x] & 0x00FFFFFF) != transparent);
				if (opaque && start < 0)
				{
					start = x;
				}
				else if (!opaque && start >= 0)
				{
					runs.push_back(std::make_pair(start, x));
					start = -1;
				}
			}
		}
		if (y == 0)
		{
			bandRuns = runs;
		}
		else if (y == height || runs != bandRuns)
		{
			for (unsigned int i = 0; i < bandRuns.size(); i++)
			{
				RECT r;
				r.left = left + bandRuns[i].first;
				r.right = left + bandRuns[i].second;
				r.top = top + bandTop;
				r.bottom = top + y;
				rects.push_back(r);
			}
			bandRuns = runs;
			bandTop = y;
		}
	}
	if (rects.empty())
	{
		// single color bitmap: the window would disappear
		LOG("Window shape: background bitmap has only one color, ignored\n");
		return;
	}

	std::vector<char> data(sizeof(RGNDATAHEADER) + rects.size() * sizeof(RECT));
	RGNDATA *rgnData = reinterpret_cast<RGNDATA*>(&data[0]);
	rgnData->rdh.dwSize = sizeof(RGNDATAHEADER);
	rgnData->rdh.iType = RDH_RECTANGLES;
	rgnData->rdh.nCount = rects.size();
	rgnData->rdh.nRgnSize = rects.size() * sizeof(RECT);
	SetRect(&rgnData->rdh.rcBound, left, top, left + width, top + height);
	memcpy(rgnData->Buffer, &rects[0], rects.size() * sizeof(RECT));
	HRGN region = ExtCreateRegion(NULL, data.size(), rgnData);
	if (region == NULL)
	{
		LOG("Window shape: failed to create region\n");
		return;
	}

	// parts of the window outside of the bitmap (e.g. status bar) are left as they are
	HRGN outside = CreateRectRgn(0, 0, wndWidth, wndHeight);
	HRGN image = CreateRectRgn(left, top, left + width, top + height);
	CombineRgn(outside, outside, image, RGN_DIFF);
	CombineRgn(region, region, outside, RGN_OR);
	DeleteObject(image);
	DeleteObject(outside);

	SetWindowRgn(hWnd, region, TRUE);	// region is owned by the system from now
	shapeApplied = true;
	shapeKey = key;
}

//---------------------------------------------------------------------------


void TfrmButtonContainer::UpdatePopupSettings(void)
{
	if (useContextMenu == appSettings.frmMain.bSpeedDialPopupMenu)
	{
        return;
	}
	useContextMenu = appSettings.frmMain.bSpeedDialPopupMenu;
	panelMain->PopupMenu = useContextMenu ? popupAddPanel : NULL;
}

void TfrmButtonContainer::FillButtonsPopup(TMenuItem* miParent, TNotifyEvent onClick)
{
	AnsiString text;

	miParent->Clear();
	TMenuItem *item, *itemGroup = NULL;
	enum { GROUP_SIZE = 25 };
	miParent->AutoHotkeys = maManual;
	for (unsigned int i=0; i<buttons.btnConf.size(); i++)
	{
		item = new TMenuItem(popupAddPanel);
		item->Tag = i;
	#if 0
		if (i > 0 && i % 50 == 0)
		{
			// scroll disappears if this is used
			item->Break = mbBarBreak;
		}
	#endif

		if ((i % GROUP_SIZE) == 0)
		{
			itemGroup = new TMenuItem(popupAddPanel);
			unsigned int limit = std::min(i+GROUP_SIZE-1, buttons.btnConf.size());
			text.sprintf("#%03d ... #%03d", i, limit);
			itemGroup->Caption = text;
			miParent->Add(itemGroup);
		}
		item->AutoHotkeys = maManual;
		AnsiString caption = "[empty caption]";
		const ButtonConf &cfg = buttons.btnConf[i];
		if (cfg.caption != "")
		{
			enum { BUTTON_CAPTION_MAX_DISPLAY_LENGTH = 64 };
			caption = cfg.caption.c_str();
			if (caption.Length() > BUTTON_CAPTION_MAX_DISPLAY_LENGTH)
			{
				caption = caption.SubString(1, BUTTON_CAPTION_MAX_DISPLAY_LENGTH) + "...";
			}
		}
		text.sprintf("#%03d: %s   |   %s", i, caption.c_str(), Button::TypeName(cfg.type));
		item->Caption = text;
		item->OnClick = onClick;
		itemGroup->Add(item);
	}
}

void __fastcall TfrmButtonContainer::popupAddPanelPopup(TObject *Sender)
{
	AnsiString text;
	text.sprintf("Container: %s", GetButtonContainerName(static_cast<ButtonContainerId>(containerId)));
	miContainerName->Caption = text;
	FillButtonsPopup(miAddEditPanel, miAddEditPanelClick);
	FillButtonsPopup(miBringHerePanel, miBringHerePanelClick);

	popupPosition = this->ScreenToClient(Mouse->CursorPos);
}
//---------------------------------------------------------------------------

void __fastcall TfrmButtonContainer::miAddEditPanelClick(TObject *Sender)
{
	TMenuItem *item = dynamic_cast<TMenuItem*>(Sender);
	assert(item);
	if (item == NULL)
		return;
	int id = item->Tag;
	buttons.Edit(id);
}

void __fastcall TfrmButtonContainer::miBringHerePanelClick(TObject *Sender)
{
	TMenuItem *item = dynamic_cast<TMenuItem*>(Sender);
	assert(item);
	if (item == NULL)
		return;
	int id = item->Tag;

	int left = popupPosition.x * 100/scalingPercentage;
	int top = popupPosition.y * 100/scalingPercentage;
	buttons.Bring(id, left, top, containerId);
}

void TfrmButtonContainer::UpdateBackgroundImage(AnsiString file, bool transparent)
{
	AnsiString asBackgroundFile;
	try
	{
		if (file != "" && file != lastImage)
		{
			asBackgroundFile.sprintf("%s\\img\\%s", ExtractFileDir(Application->ExeName).c_str(), file.c_str());
			imgBackground->Picture->Bitmap->PixelFormat = pf24bit;
			imgBackground->Picture->LoadFromFile(asBackgroundFile);
			lastImage = file;
		}
		else if (appSettings.buttonContainers[containerId].backgroundImage == "")
		{
			imgBackground->Picture = NULL;
			lastImage = "";
		}
		imgBackground->Transparent = transparent;
	}
	catch (...)
	{
		LOG("Failed to load background (%s)\n", asBackgroundFile.c_str());
	}
}

void __fastcall TfrmButtonContainer::miCopyPanelClick(TObject *Sender)
{
    buttons.CopyConfig(-1);
}
//---------------------------------------------------------------------------


void TfrmButtonContainer::obsUpdate(Observable* o, Argument * arg)
{
	const std::vector<struct SpeedDialStatus::Entry>& entries = speedDialStatus.GetEntries();
	lvStatus->Items->Count = entries.size();
	lvStatus->Invalidate();	
	if (hideEmptyStatus)
	{
		pnlStatus->Visible = showStatus && (entries.size() > 0);
	}
}

void __fastcall TfrmButtonContainer::lvStatusData(TObject *Sender,
      TListItem *Item)
{
	const std::vector<struct SpeedDialStatus::Entry>& entries = speedDialStatus.GetEntries();
	int id = Item->Index;
	const struct SpeedDialStatus::Entry& entry = entries[id];
	Item->ImageIndex = entry.type;
	Item->SubItems->Add(entry.msg);
}
//---------------------------------------------------------------------------

void TfrmButtonContainer::ShowStatusPanel(bool state)
{
	pnlStatus->Visible = state;
}


void __fastcall TfrmButtonContainer::panelMainMouseDown(TObject *Sender,
      TMouseButton Button, TShiftState Shift, int X, int Y)
{
	ShowMessage("mose down");	
}
//---------------------------------------------------------------------------

void __fastcall TfrmButtonContainer::imgBackgroundMouseDown(TObject *Sender,
      TMouseButton Button, TShiftState Shift, int X, int Y)
{
	if (!movingFrame->Visible &&
		(appSettings.frmSpeedDial.dragApplicationWithButtonContainer || borderRemoved) &&
		Button == mbLeft)
	{
		enum {SC_DRAGMOVE = 0xF012};
		ReleaseCapture();
		// borderless tray notifier is moved by itself
		TForm *form = borderRemoved ? dynamic_cast<TForm*>(Owner) : Application->MainForm;
		if (form)
			SendMessage(form->Handle, WM_SYSCOMMAND, SC_DRAGMOVE, 0);
	}
}
//---------------------------------------------------------------------------

void __fastcall TfrmButtonContainer::miConfigureButtonContainerClick(
      TObject *Sender)
{
	callbackSetKeepForeground(false);
	if (frmButtonContainerConf == NULL)
	{
		Application->CreateForm(__classid(TfrmButtonContainerConf), &frmButtonContainerConf);
	}
	ButtonContainerConf tmp = appSettings.buttonContainers[containerId];
	frmButtonContainerConf->ShowModal(containerId, &tmp);
	if (frmButtonContainerConf->isConfirmed())
	{
		if (tmp != appSettings.buttonContainers[containerId])
		{
			appSettings.buttonContainers[containerId] = tmp;
			ApplyConfig();
			appSettings.Write(Paths::GetConfig());
		}
	}
	callbackSetKeepForeground(true);
}
//---------------------------------------------------------------------------

void TfrmButtonContainer::ApplyConfig(void)
{
	const ButtonContainerConf &cfg = appSettings.buttonContainers[containerId];
	UpdateBackgroundImage(cfg.backgroundImage, cfg.backgroundImageTransparent);
	panelMain->Color = static_cast<TColor>(cfg.backgroundColor);
	UpdateWindowShape();
}

void TfrmButtonContainer::StartEditingButton(int editedPanelId)
{
	this->editedPanelId = editedPanelId;
	imgBackground->Cursor = crCross;
	movingFrame->Visible = true;

	UpdateMovingFrameCaption();
}

void TfrmButtonContainer::UpdateMovingFrame(int x, int y, int width, int height)
{
	const float scale = static_cast<float>(scalingPercentage) / 100;
	movingFrame->Left = x * scale;
	movingFrame->Top = y * scale;
	movingFrame->Width = width * scale;
	movingFrame->Height = height * scale;
	movingFrame->BringToFront();
	UpdateMovingFrameCaption();
}

void TfrmButtonContainer::UpdateMovingFrameCaption(void)
{
	// button caption and position switched periodically if there is not enough space
	static unsigned int cnt = 0;
	cnt++;
	enum { MIN_WIDTH_FOR_XYWH = 150 };	// minimum width to fit X, Y, width and height same time

	AnsiString text;
	AnsiString caption = "[unnamed]";
	const ButtonConf &cfg = buttons.btnConf[editedPanelId];
	if (cfg.caption != "")
		caption = cfg.caption.c_str();
	text.sprintf("#%02d: %s", editedPanelId, caption.Trim().c_str());
	if (movingFrame->Height >= 48)
	{
		text.cat_printf("\r\nX %d, Y %d\r\nW %d, H %d",
			movingFrame->Left, movingFrame->Top, movingFrame->Width, movingFrame->Height);
	}
	else if (movingFrame->Height >= 32)
	{
		if (movingFrame->Width >= MIN_WIDTH_FOR_XYWH)
		{
			text.cat_printf("\r\nX %d, Y %d, W %d, H %d",
				movingFrame->Left, movingFrame->Top, movingFrame->Width, movingFrame->Height);
		}
		else
		{
			int cycle = (cnt / 100) % 2;
			if (cycle == 0)
			{
				text.cat_printf("\r\nX %d, Y %d", movingFrame->Left, movingFrame->Top);
			}
			else
			{
				text.cat_printf("\r\nW %d, H %d", movingFrame->Width, movingFrame->Height);
			}
		}
	}
	else
	{
		if (movingFrame->Width >= MIN_WIDTH_FOR_XYWH)
		{
			int cycle = (cnt / 100) % 2;
			if (cycle == 1)
			{
				text.printf("X %d, Y %d, W %d, H %d",
					movingFrame->Left, movingFrame->Top, movingFrame->Width, movingFrame->Height);
			}
		}
		else
		{
			int cycle = (cnt / 100) % 3;
			if (cycle == 1)
			{
				text.printf("X %d, Y %d", movingFrame->Left, movingFrame->Top);
			}
			else if (cycle == 2)
			{
				text.printf("W %d, H %d", movingFrame->Width, movingFrame->Height);
			}
		}
	}
	lblCaption->Caption = text;
	lblCaption->Left = (movingFrame->Width - lblCaption->Width) / 2;
	lblCaption->Top = (movingFrame->Height - lblCaption->Height) / 2;
}


