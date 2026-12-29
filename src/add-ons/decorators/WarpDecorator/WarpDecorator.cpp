/*
 * Copyright 2009-2014 Haiku, Inc. All rights reserved.
 * Copyright 2026, The Beacon Project.
 * Distributed under the terms of the MIT License.
 *
 * Authors:
 *		DarkWyrm, bpmagic@columbus.rr.com
 *		Adrien Destugues, pulkomandy@gmail.com
 *		John Scipione, jscipione@gmail.com
 *
 * Beacon: WarpDecorator started as a copy of WinDecorator and was reworked
 * into a 1994 OS/2 Warp 3 style decorator (2026-12-17).
 */


/*!	Decorator resembling OS/2 Warp 3.

	- a thick 3D grey sizing border all around, the title bar inside it;
	- a full-width title bar: system menu button at the left, the title,
	  then two raised buttons at the right: maximize/restore, and close in
	  the extreme right corner (it wears Warp's hide glyph; user's choice);
	- Warp 3's default colours: dark blue-violet active title with white text,
	  pale grey inactive title with dark grey text;
	- minimize is in the system menu; close is the button with the hide
	  glyph, the system menu, or a double-click on the system menu.

	The button glyphs are Grok image_gen art (WarpGlyphs.h, generated from
	data/artwork/beacon-warp/grok_raw/decorator_glyphs_sheet_v2.jpg).
	Bevels, frames and fills are drawn with the normal drawing calls.

	Clicks: WarpWindowBehaviour sends the system menu request to the window
	(kMsgWindowSystemMenu, shown by BWindow in libbe), double-click on the
	title maximizes/restores, double-click on the system menu closes, and the
	primary button on any border resizes, as in Warp.
*/


#include "WarpDecorator.h"

#include <algorithm>
#include <new>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <FindDirectory.h>
#include <Path.h>
#include <Point.h>
#include <Rect.h>
#include <View.h>

#include <WindowPrivate.h>

#include "Desktop.h"
#include "DesktopSettings.h"
#include "DrawingEngine.h"
#include "ServerBitmap.h"
#include "ServerWindow.h"
#include "VirtualScreen.h"
#include "Window.h"

#include "WarpGlyphs.h"


//#define DEBUG_DECORATOR
#ifdef DEBUG_DECORATOR
#	define STRACE(x) printf x
#else
#	define STRACE(x) ;
#endif


enum {
	kGlyphHide = 0,
	kGlyphMinimize,
	kGlyphMaximize,
	kGlyphRestore,
	kGlyphClose,
	kGlyphSystemMenu,
	kGlyphCount
};

// Hit region the behaviour reports for the system menu button, so the
// click counter can tell a double-click on it.
static const int32 kRegionSystemMenu = Decorator::REGION_COUNT + 1;


// #pragma mark - glyphs and settings (shared by all decorators)


static ServerBitmap* sGlyphs1x[kGlyphCount];
static ServerBitmap* sGlyphs2x[kGlyphCount];
static bool sMinimizeGlyph = false;
	// false: Warp's "hide" glyph (Beacon minimize = hide to the Deskbar)
static bool sCenterTitle = false;
	// Warp 3 screenshots show the title at the left, after the system menu
static int32 sBorderWidth = 6;
	// Warp 3's own sizing border is 4 px (1 light, 2 face, 1 shadow, in
	// 640x480 screenshots); Beacon draws it 6 px with 2-step bevels so it
	// has the weight of the LaunchPad. "border_width 4" is Warp-exact.
static float sButtonRadius = 4;
	// corner radius of the title-bar buttons, as the LaunchPad's objects

// Grey ramps, outermost step first, shared with the LaunchPad
// (src/apps/deskbar/LaunchPad.cpp, DrawWarpBevel)
static const uint8 kRaisedLight[3] = { 255, 255, 232 };
static const uint8 kRaisedDark[3] = { 64, 128, 160 };
static const uint8 kSunkenDark[3] = { 128, 64, 160 };
static const uint8 kSunkenLight[3] = { 255, 232, 216 };

// rows under the title: an etched line (dark, then light)
static const float kSeparator = 2;

// the program icon the client sends (BWindow, '_WIc' settings message)
static const int32 kIconSize = 16;


static inline rgb_color
grey(uint8 value)
{
	return (rgb_color){ value, value, value, 255 };
}


static ServerBitmap*
make_glyph(const uint8* bits, int32 width, int32 height)
{
	return new(std::nothrow) UtilityBitmap(bits, width, height, B_RGBA32);
}


static void
load_glyphs()
{
	sGlyphs1x[kGlyphHide] = make_glyph(kHide1xBits, kHide1xWidth,
		kHide1xHeight);
	sGlyphs2x[kGlyphHide] = make_glyph(kHide2xBits, kHide2xWidth,
		kHide2xHeight);
	sGlyphs1x[kGlyphMinimize] = make_glyph(kMinimize1xBits, kMinimize1xWidth,
		kMinimize1xHeight);
	sGlyphs2x[kGlyphMinimize] = make_glyph(kMinimize2xBits, kMinimize2xWidth,
		kMinimize2xHeight);
	sGlyphs1x[kGlyphMaximize] = make_glyph(kMaximize1xBits, kMaximize1xWidth,
		kMaximize1xHeight);
	sGlyphs2x[kGlyphMaximize] = make_glyph(kMaximize2xBits, kMaximize2xWidth,
		kMaximize2xHeight);
	sGlyphs1x[kGlyphRestore] = make_glyph(kRestore1xBits, kRestore1xWidth,
		kRestore1xHeight);
	sGlyphs2x[kGlyphRestore] = make_glyph(kRestore2xBits, kRestore2xWidth,
		kRestore2xHeight);
	sGlyphs1x[kGlyphClose] = make_glyph(kClose1xBits, kClose1xWidth,
		kClose1xHeight);
	sGlyphs2x[kGlyphClose] = make_glyph(kClose2xBits, kClose2xWidth,
		kClose2xHeight);
	sGlyphs1x[kGlyphSystemMenu] = make_glyph(kSysmenu1xBits,
		kSysmenu1xWidth, kSysmenu1xHeight);
	sGlyphs2x[kGlyphSystemMenu] = make_glyph(kSysmenu2xBits,
		kSysmenu2xWidth, kSysmenu2xHeight);
}


static void
free_glyphs()
{
	for (int32 i = 0; i < kGlyphCount; i++) {
		if (sGlyphs1x[i] != NULL)
			sGlyphs1x[i]->ReleaseReference();
		if (sGlyphs2x[i] != NULL)
			sGlyphs2x[i]->ReleaseReference();
		sGlyphs1x[i] = sGlyphs2x[i] = NULL;
	}
}


/*!	~/config/settings/system/app_server/warp_decorator, "key value" lines:
		(close_button is gone: the hide-glyph button closes; ignored if set)
		minimize_glyph hide|minimize	(default hide)
		title_align left|center		(default left, as in Warp 3)
		border_width 3..12		(default 6; 4 is Warp-exact)
		button_radius 0..8		(default 4, as the LaunchPad)
*/
static void
load_settings()
{
	BPath path;
	if (find_directory(B_USER_SETTINGS_DIRECTORY, &path) != B_OK
		|| path.Append("system/app_server/warp_decorator") != B_OK)
		return;

	FILE* file = fopen(path.Path(), "r");
	if (file == NULL)
		return;

	char key[64];
	char value[64];
	char line[256];
	while (fgets(line, sizeof(line), file) != NULL) {
		if (line[0] == '#' || sscanf(line, "%63s %63s", key, value) != 2)
			continue;
		if (strcmp(key, "minimize_glyph") == 0)
			sMinimizeGlyph = strcmp(value, "minimize") == 0;
		else if (strcmp(key, "title_align") == 0)
			sCenterTitle = strcmp(value, "center") == 0;
		else if (strcmp(key, "border_width") == 0)
			sBorderWidth = std::min(std::max(atoi(value), 3), 12);
		else if (strcmp(key, "button_radius") == 0)
			sButtonRadius = std::min(std::max(atoi(value), 0), 8);
	}
	fclose(file);
}


// #pragma mark - WarpTab


struct WarpTab : public Decorator::Tab {
	WarpTab()
		:
		icon(NULL)
	{
	}

	virtual ~WarpTab()
	{
		if (icon != NULL)
			icon->ReleaseReference();
	}

	ServerBitmap*	icon;
		// the program's mini icon, or NULL for the generic glyph
};


// #pragma mark - WarpWindowBehaviour


class WarpWindowBehaviour : public SATWindowBehaviour {
public:
	WarpWindowBehaviour(Window* window, StackAndTile* sat)
		:
		SATWindowBehaviour(window, sat),
		fPrimaryResize(false),
		fResizeMoved(false)
	{
	}

	virtual bool MouseDown(BMessage* message, BPoint where,
		int32 lastHitRegion, int32& clickCount, int32& _hitRegion)
	{
		WarpDecorator* decorator
			= dynamic_cast<WarpDecorator*>(fWindow->Decorator());
		int32 buttons = message->FindInt32("buttons");
		int32 modifiers = message->FindInt32("modifiers");

		if (decorator == NULL || fState.IsSet()
			|| (buttons & B_PRIMARY_MOUSE_BUTTON) == 0
			|| (modifiers & (B_COMMAND_KEY | B_CONTROL_KEY | B_OPTION_KEY
				| B_SHIFT_KEY)) != 0) {
			return SATWindowBehaviour::MouseDown(message, where,
				lastHitRegion, clickCount, _hitRegion);
		}

		uint32 flags = fWindow->Flags();
		int32 tab = -1;

		// System menu: single click opens it, double-click closes.
		if (decorator->SystemMenuAt(where, tab)) {
			_hitRegion = kRegionSystemMenu;
			if (lastHitRegion != kRegionSystemMenu)
				clickCount = 1;

			fDesktop->ActivateWindow(fWindow);

			BMessage request(kMsgWindowSystemMenu);
			BRect rect = decorator->SystemMenuRect(tab);
			request.AddRect("frame", rect);
			request.AddPoint("where", BPoint(rect.left, rect.bottom + 1));
			request.AddInt32("clicks", clickCount);
			request.AddInt32("tab", tab);
			if (clickCount >= 2) {
				if ((flags & B_NOT_CLOSABLE) == 0)
					fWindow->ServerWindow()->NotifyQuitRequested();
				else
					fWindow->ServerWindow()->SendMessageToClient(&request);
			} else
				fWindow->ServerWindow()->SendMessageToClient(&request);
			return true;
		}

		Decorator::Region region = decorator->RegionAt(where, tab);

		// Double-click on the title maximizes/restores (Warp), instead of
		// Haiku's minimize.
		if (region == Decorator::REGION_TAB && clickCount >= 2
			&& lastHitRegion == Decorator::REGION_TAB
			&& (flags & B_NOT_ZOOMABLE) == 0) {
			_hitRegion = region;
			clickCount = 1;
			fWindow->ServerWindow()->NotifyZoom();
			return true;
		}

		// The primary button on a border resizes, as in Warp. Let the base
		// class run its border-resize state by presenting the click as a
		// secondary one.
		switch (region) {
			case Decorator::REGION_LEFT_BORDER:
			case Decorator::REGION_RIGHT_BORDER:
			case Decorator::REGION_TOP_BORDER:
			case Decorator::REGION_BOTTOM_BORDER:
			case Decorator::REGION_LEFT_TOP_CORNER:
			case Decorator::REGION_LEFT_BOTTOM_CORNER:
			case Decorator::REGION_RIGHT_TOP_CORNER:
			case Decorator::REGION_RIGHT_BOTTOM_CORNER:
				if ((flags & B_NOT_RESIZABLE) == 0) {
					fDesktop->ActivateWindow(fWindow);
					message->ReplaceInt32("buttons",
						B_SECONDARY_MOUSE_BUTTON);
					fPrimaryResize = true;
					fResizeMoved = false;
					fResizeStart = where;
				}
				break;
			default:
				break;
		}

		return SATWindowBehaviour::MouseDown(message, where, lastHitRegion,
			clickCount, _hitRegion);
	}

	virtual void MouseMoved(BMessage* message, BPoint where, bool isFake)
	{
		if (fPrimaryResize && !fResizeMoved) {
			BPoint delta = where - fResizeStart;
			if (delta.x * delta.x + delta.y * delta.y > 16)
				fResizeMoved = true;
		}
		SATWindowBehaviour::MouseMoved(message, where, isFake);
	}

	virtual void MouseUp(BMessage* message, BPoint where)
	{
		bool undoSendBehind = fPrimaryResize && !fResizeMoved;
		fPrimaryResize = false;
		SATWindowBehaviour::MouseUp(message, where);

		// The border-resize state sends the window behind on a click that
		// did not move (Haiku's right-click behaviour); a primary click on
		// a Warp border must keep the window in front.
		if (undoSendBehind)
			fDesktop->ActivateWindow(fWindow);
	}

private:
	bool		fPrimaryResize;
	bool		fResizeMoved;
	BPoint		fResizeStart;
};


// #pragma mark - WarpDecorAddOn


WarpDecorAddOn::WarpDecorAddOn(image_id id, const char* name)
	:
	DecorAddOn(id, name)
{
	load_settings();
	load_glyphs();
}


WarpDecorAddOn::~WarpDecorAddOn()
{
	free_glyphs();
}


WindowBehaviour*
WarpDecorAddOn::AllocateWindowBehaviour(Window* window)
{
	return new(std::nothrow) WarpWindowBehaviour(window,
		window->Desktop()->GetStackAndTile());
}


Decorator*
WarpDecorAddOn::_AllocateDecorator(DesktopSettings& settings, BRect rect,
	Desktop* desktop)
{
	return new(std::nothrow) WarpDecorator(settings, rect, desktop);
}


// #pragma mark - WarpDecorator


WarpDecorator::WarpDecorator(DesktopSettings& settings, BRect frame,
	Desktop* desktop)
	:
	SATDecorator(settings, frame, desktop),
	fWarpDesktop(desktop),
	// OS/2 Presentation Manager greys (SYSCLR_PALEGRAY / DARKGRAY)
	fFaceColor((rgb_color){ 204, 204, 204, 255 }),
	fLightColor((rgb_color){ 255, 255, 255, 255 }),
	fShadowColor((rgb_color){ 128, 128, 128, 255 }),
	fDarkColor((rgb_color){ 0, 0, 0, 255 }),
	// Warp 3 default scheme, measured from 1994 screenshots: active title
	// RGB 64,0,128 with white text, inactive title pale grey with dark grey
	// text.
	fActiveTitleColor((rgb_color){ 64, 0, 128, 255 }),
	fActiveTextColor((rgb_color){ 255, 255, 255, 255 }),
	fInactiveTitleColor((rgb_color){ 204, 204, 204, 255 }),
	fInactiveTextColor((rgb_color){ 128, 128, 128, 255 }),
	fHighlightTitleColor((rgb_color){ 0, 128, 128, 255 })
{
	STRACE(("WarpDecorator:\n"));
}


WarpDecorator::~WarpDecorator()
{
	STRACE(("~WarpDecorator()\n"));
}


void
WarpDecorator::Draw(BRect updateRect)
{
	fDrawingEngine->SetDrawState(&fDrawState);

	_DrawFrame(updateRect & fBorderRect);
	if (IsOutlineResizing())
		_DrawOutlineFrame(updateRect & fOutlineBorderRect);
	_DrawTabs(updateRect & fTitleBarRect);
}


void
WarpDecorator::Draw()
{
	fDrawingEngine->SetDrawState(&fDrawState);

	_DrawFrame(fBorderRect);
	if (IsOutlineResizing())
		_DrawOutlineFrame(fOutlineBorderRect);
	_DrawTabs(fTitleBarRect);
}


Decorator::Region
WarpDecorator::RegionAt(BPoint where, int32& tabIndex) const
{
	tabIndex = -1;

	for (int32 i = 0; i < fTabList.CountItems(); i++) {
		Decorator::Tab* tab = fTabList.ItemAt(i);
		if (tab->minimizeRect.IsValid() && tab->minimizeRect.Contains(where)) {
			tabIndex = i;
			return REGION_MINIMIZE_BUTTON;
		}
		if (tab->zoomRect.IsValid() && tab->zoomRect.Contains(where)) {
			tabIndex = i;
			return REGION_ZOOM_BUTTON;
		}
		if (tab->closeRect.IsValid() && tab->closeRect.Contains(where)) {
			tabIndex = i;
			return REGION_CLOSE_BUTTON;
		}
		if (tab->tabRect.Contains(where)) {
			// the system menu button reports as the tab here; the
			// behaviour asks SystemMenuAt() before this
			tabIndex = i;
			return REGION_TAB;
		}
	}

	if (!fBorderRect.Contains(where) || fFrame.Contains(where)
		|| fTitleBarRect.Contains(where)) {
		return REGION_NONE;
	}

	// Borders: the corners (a title bar's height along each edge) resize in
	// both directions.
	float corner = std::max(_TitleHeight(), 16.0f) + fBorderWidth;
	bool left = where.x < fFrame.left;
	bool right = where.x > fFrame.right;
	bool top = where.y < fBorderRect.top + fBorderWidth;
	bool bottom = where.y > fFrame.bottom;
	bool nearLeft = where.x < fBorderRect.left + corner;
	bool nearRight = where.x > fBorderRect.right - corner;
	bool nearTop = where.y < fBorderRect.top + corner;
	bool nearBottom = where.y > fBorderRect.bottom - corner;

	if ((top && nearLeft) || (left && nearTop))
		return REGION_LEFT_TOP_CORNER;
	if ((top && nearRight) || (right && nearTop))
		return REGION_RIGHT_TOP_CORNER;
	if ((bottom && nearLeft) || (left && nearBottom))
		return REGION_LEFT_BOTTOM_CORNER;
	if ((bottom && nearRight) || (right && nearBottom))
		return REGION_RIGHT_BOTTOM_CORNER;
	if (left)
		return REGION_LEFT_BORDER;
	if (right)
		return REGION_RIGHT_BORDER;
	if (top)
		return REGION_TOP_BORDER;
	return REGION_BOTTOM_BORDER;
}


void
WarpDecorator::UpdateColors(DesktopSettings& settings)
{
	// Keep the Stack & Tile highlight colours of the base class; the Warp
	// palette above is fixed (it is the look, not a user colour).
	SATDecorator::UpdateColors(settings);
}


bool
WarpDecorator::SystemMenuAt(BPoint where, int32& tabIndex) const
{
	for (int32 i = 0; i < fTabList.CountItems(); i++) {
		BRect rect = _SystemMenuRect(fTabList.ItemAt(i));
		if (rect.IsValid() && rect.Contains(where)) {
			tabIndex = i;
			return true;
		}
	}
	return false;
}


BRect
WarpDecorator::SystemMenuRect(int32 tabIndex) const
{
	Decorator::Tab* tab = _TabAt(tabIndex);
	if (tab == NULL)
		return BRect();
	return _SystemMenuRect(tab);
}


// #pragma mark - protected


float
WarpDecorator::_TitleHeight() const
{
	font_height fontHeight;
	fDrawState.Font().GetHeight(fontHeight);
	// tall enough for a 16 px icon in a bevelled button
	float height = ceilf(fontHeight.ascent + fontHeight.descent) + 8;
	if (fTopTab != NULL && fTopTab->look == B_FLOATING_WINDOW_LOOK)
		return std::max(height - 4, 16.0f);
	return std::max(height, 22.0f);
}


BRect
WarpDecorator::_SystemMenuRect(const Decorator::Tab* tab) const
{
	if (tab == NULL || !tab->tabRect.IsValid())
		return BRect();
	// the bottom rows of the tab rect are the etched separator
	BRect rect = tab->tabRect;
	rect.bottom -= kSeparator;
	rect.right = rect.left + rect.Height();
	return rect;
}


void
WarpDecorator::_DoLayout()
{
	STRACE(("WarpDecorator()::_DoLayout()\n"));

	const float scale = std::max(fDrawState.Font().Size() / 12.0f, 1.0f);
	bool hasTab = false;

	switch ((int)fTopTab->look) {
		case B_MODAL_WINDOW_LOOK:
			fBorderWidth = sBorderWidth;
			break;
		case B_TITLED_WINDOW_LOOK:
		case B_DOCUMENT_WINDOW_LOOK:
			hasTab = true;
			fBorderWidth = sBorderWidth;
			break;
		case B_FLOATING_WINDOW_LOOK:
		case kLeftTitledWindowLook:
			hasTab = true;
			fBorderWidth = 3;
			break;
		case B_BORDERED_WINDOW_LOOK:
			fBorderWidth = 1;
			break;
		default:
			fBorderWidth = 0;
			break;
	}
	if (fBorderWidth > 1)
		fBorderWidth = int32(fBorderWidth * scale);

	float titleHeight = hasTab ? _TitleHeight() + kSeparator : 0;
		// + the etched separator under the title

	if (fBorderWidth > 0) {
		// the left and right borders run beside the title bar too
		fTopBorder.Set(fFrame.left - fBorderWidth,
			fFrame.top - titleHeight - fBorderWidth,
			fFrame.right + fBorderWidth, fFrame.top - titleHeight - 1);
		fLeftBorder.Set(fFrame.left - fBorderWidth, fFrame.top - titleHeight,
			fFrame.left - 1, fFrame.bottom);
		fRightBorder.Set(fFrame.right + 1, fFrame.top - titleHeight,
			fFrame.right + fBorderWidth, fFrame.bottom);
		fBottomBorder.Set(fFrame.left - fBorderWidth, fFrame.bottom + 1,
			fFrame.right + fBorderWidth, fFrame.bottom + fBorderWidth);
	} else {
		fLeftBorder.Set(0.0, 0.0, -1.0, -1.0);
		fRightBorder.Set(0.0, 0.0, -1.0, -1.0);
		fTopBorder.Set(0.0, 0.0, -1.0, -1.0);
		fBottomBorder.Set(0.0, 0.0, -1.0, -1.0);
	}

	fBorderRect = fFrame;
	fBorderRect.InsetBy(-fBorderWidth, -fBorderWidth);
	fBorderRect.top -= titleHeight;

	// no resize knob in Warp: every border resizes
	fResizeRect.Set(0, 0, -1, -1);
	fBorderResizeLength = 0;
	fResizeKnobSize = 0;

	if (hasTab) {
		_DoTabLayout();
	} else {
		for (int32 i = 0; i < fTabList.CountItems(); i++) {
			Decorator::Tab* tab = fTabList.ItemAt(i);
			tab->tabRect.Set(0.0, 0.0, -1.0, -1.0);
			tab->closeRect.Set(0.0, 0.0, -1.0, -1.0);
			tab->zoomRect.Set(0.0, 0.0, -1.0, -1.0);
			tab->minimizeRect.Set(0.0, 0.0, -1.0, -1.0);
		}
		fTabsRegion.MakeEmpty();
		fTitleBarRect.Set(0.0, 0.0, -1.0, -1.0);
	}
}


/*!	The title bar spans the window; stacked windows (Stack & Tile) share it
	in equal parts, each with its own system menu and buttons.
*/
void
WarpDecorator::_DoTabLayout()
{
	float titleHeight = _TitleHeight() + kSeparator;
	fTitleBarRect.Set(fFrame.left, fFrame.top - titleHeight, fFrame.right,
		fFrame.top - 1);

	int32 count = fTabList.CountItems();
	float width = (fTitleBarRect.Width() + 1) / std::max(count, (int32)1);
	float button = titleHeight - kSeparator;
		// square cells, as high as the title row; the bevelled button is
		// drawn 1 px inside its cell, so neighbours have a 2 px gap

	for (int32 i = 0; i < count; i++) {
		Decorator::Tab* tab = fTabList.ItemAt(i);
		BRect& tabRect = tab->tabRect;
		tabRect = fTitleBarRect;
		tabRect.left = floorf(fTitleBarRect.left + i * width);
		if (i < count - 1)
			tabRect.right = floorf(fTitleBarRect.left + (i + 1) * width) - 1;
		tab->tabOffset = uint32(tabRect.left - fTitleBarRect.left);
		tab->tabLocation = 0;
		tab->textOffset = 4;

		BRect buttonRect(tabRect.right - button + 1, tabRect.top,
			tabRect.right, tabRect.bottom - kSeparator);

		tab->closeRect.Set(0, 0, -1, -1);
		tab->zoomRect.Set(0, 0, -1, -1);
		tab->minimizeRect.Set(0, 0, -1, -1);

		// Beacon (user, 2026-12-17): the left button keeps Warp's hide
		// glyph but closes the window. Minimize is in the system menu.
		// Not-closable windows leave the button out, as the old optional
		// close button did. There is no other close button.
		// The close box is always in the extreme right corner (user,
		// 2026-12-17); maximize/restore sits to its left. Stacked windows:
		// each tab has its own pair at its right end.
		float minRight = _SystemMenuRect(tab).right + button * 2;
		if ((tab->flags & B_NOT_CLOSABLE) == 0
			&& tab->look != B_FLOATING_WINDOW_LOOK
			&& buttonRect.left > minRight) {
			tab->closeRect = buttonRect;
			buttonRect.OffsetBy(-button, 0);
		}
		if ((tab->flags & B_NOT_ZOOMABLE) == 0 && buttonRect.left > minRight)
			tab->zoomRect = buttonRect;

		tab->minTabSize = button * 4;
		tab->maxTabSize = tabRect.Width();

		// truncate the title to the room between the buttons
		float textLeft = _SystemMenuRect(tab).right + 1 + tab->textOffset;
		float textRight = tabRect.right;
		if (tab->zoomRect.IsValid())
			textRight = tab->zoomRect.left;
		else if (tab->closeRect.IsValid())
			textRight = tab->closeRect.left;
		textRight -= tab->textOffset;

		tab->truncatedTitle = Title(tab);
		fDrawState.Font().TruncateString(&tab->truncatedTitle,
			B_TRUNCATE_END, std::max(textRight - textLeft, 0.0f));
		tab->truncatedTitleLength = tab->truncatedTitle.Length();
	}

	fTabsRegion = fTitleBarRect;
}


void
WarpDecorator::_DrawFrame(BRect invalid)
{
	if (fTopTab->look == B_NO_BORDER_WINDOW_LOOK || !invalid.IsValid())
		return;
	if (fBorderRect == fFrame)
		return;

	BRect r = fBorderRect;

	if (fTopTab->look == B_BORDERED_WINDOW_LOOK) {
		fDrawingEngine->StrokeRect(r, fDarkColor);
		return;
	}

	// Outer raised bevel, face, inner sunken bevel around the title bar
	// and the contents. Each bevel step is one ring: light top/left,
	// dark bottom/right (sunken: the other way round), in the LaunchPad's
	// grey ramps.
	int32 steps = fBorderWidth >= 9 ? 3 : fBorderWidth >= 6 ? 2 : 1;

	for (int32 i = 0; i < steps; i++) {
		_DrawRing(r, grey(kRaisedLight[i]), grey(kRaisedDark[i]));
		r.InsetBy(1, 1);
	}
	for (int32 i = steps; i < fBorderWidth - steps; i++) {
		fDrawingEngine->StrokeRect(r, fFaceColor);
		r.InsetBy(1, 1);
	}
	for (int32 i = 0; i < steps && fBorderWidth > steps; i++) {
		_DrawRing(r, grey(kSunkenDark[i]), grey(kSunkenLight[i]));
		r.InsetBy(1, 1);
	}
}


void
WarpDecorator::_DrawRing(BRect r, const rgb_color& topLeft,
	const rgb_color& bottomRight)
{
	fDrawingEngine->StrokeLine(r.LeftTop(), r.RightTop(), topLeft);
	fDrawingEngine->StrokeLine(r.LeftTop(), r.LeftBottom(), topLeft);
	fDrawingEngine->StrokeLine(BPoint(r.right, r.top + 1), r.RightBottom(),
		bottomRight);
	fDrawingEngine->StrokeLine(BPoint(r.left + 1, r.bottom), r.RightBottom(),
		bottomRight);
}


void
WarpDecorator::_DrawTab(Decorator::Tab* tab, BRect invalid)
{
	const BRect& tabRect = tab->tabRect;
	if (!tabRect.IsValid() || !invalid.Intersects(tabRect)
		|| fTopTab->look == B_NO_BORDER_WINDOW_LOOK) {
		return;
	}

	rgb_color title = _TitleColor(tab);

	BRect fill(tabRect);
	fill.bottom -= kSeparator;
	fDrawingEngine->FillRect(fill & invalid, title);

	// etched separator between the title bar and the contents
	fDrawingEngine->StrokeLine(BPoint(tabRect.left, tabRect.bottom - 1),
		BPoint(tabRect.right, tabRect.bottom - 1), grey(kSunkenDark[0]));
	fDrawingEngine->StrokeLine(BPoint(tabRect.left, tabRect.bottom),
		tabRect.RightBottom(), grey(kSunkenLight[0]));

	// stacked tabs: a divider between the parts
	if (tabRect.right < fTitleBarRect.right) {
		fDrawingEngine->StrokeLine(BPoint(tabRect.right, tabRect.top),
			BPoint(tabRect.right, tabRect.bottom - kSeparator), fShadowColor);
	}

	_DrawSystemMenu(tab);
	_DrawTitle(tab, tabRect);
	_DrawButtons(tab, invalid);
}


void
WarpDecorator::_DrawTitle(Decorator::Tab* tab, BRect rect)
{
	bool focus = IsFocus(tab);
	rgb_color title = _TitleColor(tab);

	fDrawingEngine->SetHighColor(focus ? fActiveTextColor : fInactiveTextColor);
	fDrawingEngine->SetLowColor(title);
	fDrawingEngine->SetFont(fDrawState.Font());

	font_height fontHeight;
	fDrawState.Font().GetHeight(fontHeight);

	const BRect& tabRect = tab->tabRect;
	BPoint titlePos;
	// Warp 3 puts the title at the left, after the system menu button
	// ("title_align center" centres it in the room between the buttons)
	titlePos.x = _SystemMenuRect(tab).right + 1 + tab->textOffset;
	if (sCenterTitle) {
		float right = tabRect.right;
		if (tab->zoomRect.IsValid())
			right = tab->zoomRect.left;
		else if (tab->closeRect.IsValid())
			right = tab->closeRect.left;
		float width = fDrawState.Font().StringWidth(tab->truncatedTitle,
			tab->truncatedTitleLength);
		titlePos.x = std::max(titlePos.x,
			floorf((titlePos.x + right - tab->textOffset - width) / 2));
	}
	titlePos.y = floorf((tabRect.top + tabRect.bottom - kSeparator
		+ fontHeight.ascent - fontHeight.descent) / 2.0f + 0.5f);

	fDrawingEngine->DrawString(tab->truncatedTitle, tab->truncatedTitleLength,
		titlePos);
}


void
WarpDecorator::_DrawButtons(Decorator::Tab* tab, const BRect& invalid)
{
	if (tab->minimizeRect.IsValid() && invalid.Intersects(tab->minimizeRect))
		_DrawMinimize(tab, false, tab->minimizeRect);
	if (tab->zoomRect.IsValid() && invalid.Intersects(tab->zoomRect))
		_DrawZoom(tab, false, tab->zoomRect);
	if (tab->closeRect.IsValid() && invalid.Intersects(tab->closeRect))
		_DrawClose(tab, false, tab->closeRect);
}


void
WarpDecorator::_DrawMinimize(Decorator::Tab* tab, bool direct, BRect rect)
{
	_DrawRaised(rect, tab->minimizePressed, _TitleColor(tab));
	_DrawGlyph(sMinimizeGlyph ? kGlyphMinimize : kGlyphHide, rect,
		tab->minimizePressed);
}


void
WarpDecorator::_DrawZoom(Decorator::Tab* tab, bool direct, BRect rect)
{
	_DrawRaised(rect, tab->zoomPressed, _TitleColor(tab));
	_DrawGlyph(_IsZoomed(tab) ? kGlyphRestore : kGlyphMaximize, rect,
		tab->zoomPressed);
}


void
WarpDecorator::_DrawClose(Decorator::Tab* tab, bool direct, BRect rect)
{
	// the close button wears Warp's hide (minimize) glyph, as the user asked
	_DrawRaised(rect, tab->closePressed, _TitleColor(tab));
	_DrawGlyph(sMinimizeGlyph ? kGlyphMinimize : kGlyphHide, rect,
		tab->closePressed);
}


void
WarpDecorator::_MoveBy(BPoint offset)
{
	for (int32 i = 0; i < fTabList.CountItems(); i++) {
		Decorator::Tab* tab = fTabList.ItemAt(i);
		tab->zoomRect.OffsetBy(offset);
		tab->closeRect.OffsetBy(offset);
		tab->minimizeRect.OffsetBy(offset);
		tab->tabRect.OffsetBy(offset);
	}

	fFrame.OffsetBy(offset);
	fTitleBarRect.OffsetBy(offset);
	fTabsRegion.OffsetBy(offset);
	fResizeRect.OffsetBy(offset);
	fBorderRect.OffsetBy(offset);

	fLeftBorder.OffsetBy(offset);
	fRightBorder.OffsetBy(offset);
	fTopBorder.OffsetBy(offset);
	fBottomBorder.OffsetBy(offset);
}


void
WarpDecorator::_ResizeBy(BPoint offset, BRegion* dirty)
{
	BRect oldBorder = fBorderRect;
	BRect oldTitle = fTitleBarRect;
	BRect oldLeft = fLeftBorder;
	BRect oldRight = fRightBorder;
	BRect oldBottom = fBottomBorder;
	BRect oldTop = fTopBorder;
	bool wasZoomed = fTopTab != NULL && _IsZoomed(fTopTab);

	fFrame.right += offset.x;
	fFrame.bottom += offset.y;

	_DoLayout();

	if (dirty == NULL)
		return;

	// The bevels sit on the outer and inner edges, so both the old and new
	// right/bottom borders must be redrawn; the title bar is redrawn whole
	// (its buttons move with the right edge).
	dirty->Include(oldTitle);
	dirty->Include(fTitleBarRect);
	dirty->Include(oldRight);
	dirty->Include(fRightBorder);
	dirty->Include(oldBottom);
	dirty->Include(fBottomBorder);
	dirty->Include(oldTop | fTopBorder);
	dirty->Include(oldLeft | fLeftBorder);
	(void)oldBorder;

	if (fTopTab != NULL && wasZoomed != _IsZoomed(fTopTab))
		dirty->Include(fTitleBarRect);
}


void
WarpDecorator::_SetFocus(Decorator::Tab* tab)
{
	tab->buttonFocus = IsFocus(tab)
		|| ((tab->look == B_FLOATING_WINDOW_LOOK
			|| tab->look == kLeftTitledWindowLook)
			&& (tab->flags & B_AVOID_FOCUS) != 0);
}


bool
WarpDecorator::_SetTabLocation(Decorator::Tab* tab, float location,
	bool isShifting, BRegion* updateRegion)
{
	// Warp title bars fill the window; the tab does not slide.
	return false;
}


bool
WarpDecorator::_MoveTab(int32 from, int32 to, bool isMoving,
	BRegion* updateRegion)
{
	_DoLayout();
	if (updateRegion != NULL)
		updateRegion->Include(fTitleBarRect);
	return true;
}


void
WarpDecorator::_GetFootprint(BRegion* region)
{
	if (region == NULL)
		return;

	region->MakeEmpty();
	if (fTopTab->look == B_NO_BORDER_WINDOW_LOOK)
		return;

	region->Include(fTopBorder);
	region->Include(fLeftBorder);
	region->Include(fRightBorder);
	region->Include(fBottomBorder);

	if (fTitleBarRect.IsValid())
		region->Include(fTitleBarRect);
}


Decorator::Tab*
WarpDecorator::_AllocateNewTab()
{
	WarpTab* tab = new(std::nothrow) WarpTab;
	if (tab == NULL)
		return NULL;
	_SetFocus(tab);
	return tab;
}


/*!	BWindow sends its program's mini icon once, when it is first shown:
	a kMsgWindowIcon ('_WIc') message with "be:warp icon" (16x16 B_RGBA32
	bits) and "be:warp title". Other decorators ignore it; anything else
	goes to the base class.
*/
bool
WarpDecorator::_SetSettings(const BMessage& settings, BRegion* updateRegion)
{
	const void* data;
	ssize_t size;
	if (settings.what != kMsgWindowIcon
		|| settings.FindData("be:warp icon", B_RAW_TYPE, &data, &size) != B_OK)
		return SATDecorator::_SetSettings(settings, updateRegion);
	if (size != kIconSize * kIconSize * 4)
		return false;

	// with Stack & Tile several windows share the title bar: find the tab
	// by its title (the first one if there is only one)
	const char* title = settings.GetString("be:warp title", "");
	WarpTab* target = NULL;
	for (int32 i = 0; i < fTabList.CountItems(); i++) {
		Decorator::Tab* tab = fTabList.ItemAt(i);
		if (fTabList.CountItems() == 1 || tab->title == title) {
			target = static_cast<WarpTab*>(tab);
			break;
		}
	}
	if (target == NULL)
		return false;

	ServerBitmap* icon = new(std::nothrow) UtilityBitmap((const uint8*)data,
		kIconSize, kIconSize, B_RGBA32);
	if (icon == NULL)
		return false;
	if (target->icon != NULL)
		target->icon->ReleaseReference();
	target->icon = icon;

	if (updateRegion != NULL)
		updateRegion->Include(_SystemMenuRect(target));
	return true;
}


// #pragma mark - private


/*!	Coverage (0..16) of pixel (x, y) by a rounded rect: \a r is in pixel
	cells (right and bottom inclusive), circle centres in continuous
	coordinates, 4x4 samples, the same geometry as the LaunchPad's
	FillWarpRoundRect() (src/apps/deskbar/LaunchPad.cpp).
*/
static int32
round_rect_coverage(int32 x, int32 y, const BRect& r, float radius)
{
	if (x < r.left || x > r.right || y < r.top || y > r.bottom)
		return 0;
	float rad = std::max(0.0f, std::min(radius,
		floorf(std::min(r.Width() + 1, r.Height() + 1) / 2)));
	float cx = x < r.left + rad ? r.left + rad
		: x > r.right - rad ? r.right + 1 - rad : -1;
	float cy = y < r.top + rad ? r.top + rad
		: y > r.bottom - rad ? r.bottom + 1 - rad : -1;
	if (cx < 0 || cy < 0)
		return 16;
	int32 inside = 0;
	for (int32 sy = 0; sy < 4; sy++) {
		for (int32 sx = 0; sx < 4; sx++) {
			float dx = x + (sx + 0.5f) / 4 - cx;
			float dy = y + (sy + 0.5f) / 4 - cy;
			if (dx * dx + dy * dy <= rad * rad)
				inside++;
		}
	}
	return inside;
}


/*!	A Warp button with rounded corners, drawn 1 px inside its cell \a r
	over the title colour \a behind. Like the LaunchPad's DrawWarpPanel():
	per bevel step, fill the round rect in the bottom-right shade, then the
	same rect 1 px short on the right and bottom in the top-left shade, so
	the two meet along the curves; finally the face.
	Pressed: a black rim and a sunken step, so the button visibly sinks
	(the glyph moves 1 px down and right as well).

	The layers are composited here, with grey-scale antialiasing, into a
	small bitmap: app_server's FillRoundRect() follows the subpixel (LCD)
	antialiasing setting and leaves coloured fringes on grey chrome.
*/
void
WarpDecorator::_DrawRaised(BRect r, bool pressed, const rgb_color& behind)
{
	int32 width = r.IntegerWidth() + 1;
	int32 height = r.IntegerHeight() + 1;
	if (width <= 0 || height <= 0)
		return;

	struct Layer {
		BRect		rect;
		float		radius;
		rgb_color	color;
	};
	Layer layers[12];
	int32 count = 0;

	const float scale = std::max(fDrawState.Font().Size() / 12.0f, 1.0f);
	float radius = roundf(sButtonRadius * scale);
	BRect b(0, 0, width - 1, height - 1);
	b.InsetBy(1, 1);
	int32 steps = b.Height() >= 15 ? 2 : 1;

	if (pressed) {
		layers[count++] = (Layer){ b, radius, grey(0) };
		b.InsetBy(1, 1);
		radius = std::max(radius - 1, 0.0f);
	}
	for (int32 i = 0; i < steps; i++) {
		rgb_color topLeft = pressed ? grey(kSunkenDark[i])
			: grey(kRaisedLight[i]);
		rgb_color bottomRight = pressed ? grey(kSunkenLight[i])
			: grey(kRaisedDark[i]);
		layers[count++] = (Layer){ b, radius, bottomRight };
		BRect light(b);
		light.right--;
		light.bottom--;
		layers[count++] = (Layer){ light, radius, topLeft };
		b.InsetBy(1, 1);
		radius = std::max(radius - 1, 0.0f);
	}
	layers[count++] = (Layer){ b, radius, fFaceColor };

	uint8* bits = new(std::nothrow) uint8[width * height * 4];
	if (bits == NULL)
		return;
	for (int32 y = 0; y < height; y++) {
		for (int32 x = 0; x < width; x++) {
			int32 red = behind.red, green = behind.green, blue = behind.blue;
			for (int32 i = 0; i < count; i++) {
				int32 cover = round_rect_coverage(x, y, layers[i].rect,
					layers[i].radius);
				if (cover == 0)
					continue;
				red += (layers[i].color.red - red) * cover / 16;
				green += (layers[i].color.green - green) * cover / 16;
				blue += (layers[i].color.blue - blue) * cover / 16;
			}
			uint8* p = bits + (y * width + x) * 4;
			// B_RGBA32 is B, G, R, A in memory
			p[0] = blue;
			p[1] = green;
			p[2] = red;
			p[3] = 255;
		}
	}

	ServerBitmap* bitmap = new(std::nothrow) UtilityBitmap(bits, width,
		height, B_RGBA32);
	delete[] bits;
	if (bitmap == NULL)
		return;
	drawing_mode oldMode;
	fDrawingEngine->SetDrawingMode(B_OP_COPY, oldMode);
	fDrawingEngine->DrawBitmap(bitmap, bitmap->Bounds(), r);
	fDrawingEngine->SetDrawingMode(oldMode);
	bitmap->ReleaseReference();
}


rgb_color
WarpDecorator::_TitleColor(Decorator::Tab* tab)
{
	if (RegionHighlight(REGION_TAB) == HIGHLIGHT_STACK_AND_TILE)
		return fHighlightTitleColor;
	return IsFocus(tab) ? fActiveTitleColor : fInactiveTitleColor;
}


void
WarpDecorator::_DrawGlyph(int32 glyph, BRect rect, bool pressed)
{
	if (glyph < 0 || glyph >= kGlyphCount)
		return;

	// 2x art for big title bars, else 1x; never scaled, so pixels stay
	// crisp
	ServerBitmap* bitmap = sGlyphs1x[glyph];
	if (sGlyphs2x[glyph] != NULL && rect.Height() + 1 >= 30
		&& rect.Height() + 1 >= sGlyphs2x[glyph]->Height() + 8)
		bitmap = sGlyphs2x[glyph];
	if (bitmap == NULL)
		return;

	float width = bitmap->Width();
	float height = bitmap->Height();
	BRect dest;
	dest.left = floorf(rect.left + (rect.Width() + 1 - width) / 2);
	dest.top = floorf(rect.top + (rect.Height() + 1 - height) / 2);
	dest.right = dest.left + width - 1;
	dest.bottom = dest.top + height - 1;
	if (pressed)
		dest.OffsetBy(1, 1);

	drawing_mode oldMode;
	fDrawingEngine->SetDrawingMode(B_OP_ALPHA, oldMode);
	fDrawingEngine->SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);
	fDrawingEngine->DrawBitmap(bitmap, bitmap->Bounds(), dest);
	fDrawingEngine->SetDrawingMode(oldMode);
}


void
WarpDecorator::_DrawSystemMenu(Decorator::Tab* tab)
{
	BRect rect = _SystemMenuRect(tab);
	if (!rect.IsValid())
		return;

	// a bevelled button like the others, holding the program's own mini
	// icon (sent by the client) or else the generic Grok glyph
	_DrawRaised(rect, false, _TitleColor(tab));

	ServerBitmap* icon = static_cast<WarpTab*>(tab)->icon;
	if (icon == NULL) {
		_DrawGlyph(kGlyphSystemMenu, rect, false);
		return;
	}

	BRect dest(0, 0, kIconSize - 1, kIconSize - 1);
	dest.OffsetTo(floorf(rect.left + (rect.Width() + 1 - kIconSize) / 2),
		floorf(rect.top + (rect.Height() + 1 - kIconSize) / 2));
	drawing_mode oldMode;
	fDrawingEngine->SetDrawingMode(B_OP_ALPHA, oldMode);
	fDrawingEngine->SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);
	fDrawingEngine->DrawBitmap(icon, icon->Bounds(), dest);
	fDrawingEngine->SetDrawingMode(oldMode);
}


bool
WarpDecorator::_IsZoomed(Decorator::Tab* tab) const
{
	if (fWarpDesktop == NULL || !fBorderRect.IsValid())
		return false;

	// Haiku zooms to the screen less the Deskbar; call it maximized when
	// three screen edges are touched.
	BRect screen = fWarpDesktop->VirtualScreen().Frame();
	int32 touching = 0;
	if (fBorderRect.left <= screen.left + 2)
		touching++;
	if (fBorderRect.top <= screen.top + 2)
		touching++;
	if (fBorderRect.right >= screen.right - 2)
		touching++;
	if (fBorderRect.bottom >= screen.bottom - 2)
		touching++;
	return touching >= 3;
}


// #pragma mark - DecorAddOn


extern "C" DecorAddOn*
instantiate_decor_addon(image_id id, const char* name)
{
	return new(std::nothrow) WarpDecorAddOn(id, name);
}
