/*
Open Tracker License

Terms and Conditions

Copyright (c) 1991-2000, Be Incorporated. All rights reserved.

Permission is hereby granted, free of charge, to any person obtaining a copy of
this software and associated documentation files (the "Software"), to deal in
the Software without restriction, including without limitation the rights to
use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies
of the Software, and to permit persons to whom the Software is furnished to do
so, subject to the following conditions:

The above copyright notice and this permission notice applies to all licensees
and shall be included in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF TITLE, MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL
BE INCORPORATED BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN
AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF, OR IN CONNECTION
WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

Except as contained in this notice, the name of Be Incorporated shall not be
used in advertising or otherwise to promote the sale, use or other dealings in
this Software without prior written authorization from Be Incorporated.

Tracker(TM), Be(R), BeOS(R), and BeIA(TM) are trademarks or registered
trademarks of Be Incorporated in the United States and other countries. Other
brand product names are registered trademarks or trademarks of their respective
holders.
All rights reserved.
*/


#include "BarMenuTitle.h"

#include <algorithm>
#include <Bitmap.h>
#include <ControlLook.h>
#include <Debug.h>
#include <Region.h>

#include "BarApp.h"
#include "BarView.h"
#include "BarWindow.h"
#include "DeskbarMenu.h"
#include "LaunchPad.h"


TBarMenuTitle::TBarMenuTitle(float width, float height, const BBitmap* icon,
	BMenu* menu, TBarView* barView)
	:
	BMenuItem(menu, new BMessage(B_REFS_RECEIVED)),
	fWidth(width),
	fHeight(height),
	fIcon(icon),
	fLeafIcon(NULL),
	fMenu(menu),
	fBarView(barView),
	fInitStatus(B_NO_INIT)
{
	if (fIcon == NULL || fMenu == NULL || fBarView == NULL)
		fInitStatus = B_BAD_VALUE;
	else
		fInitStatus = B_OK;
}


TBarMenuTitle::~TBarMenuTitle()
{
}


void
TBarMenuTitle::SetContentSize(float width, float height)
{
	fWidth = width;
	fHeight = height;
}


void
TBarMenuTitle::SetLeafIcon(const BBitmap* leaf)
{
	fLeafIcon = leaf;
}


void
TBarMenuTitle::GetContentSize(float* width, float* height)
{
	*width = fWidth;
	*height = fHeight;
}


void
TBarMenuTitle::Draw()
{
	BMenu* menu = Menu();
	if (fInitStatus != B_OK || menu == NULL) {
		LaunchPadLog("title Draw skipped: init %" B_PRId32 " menu %p",
			fInitStatus, menu);
		return;
	}

	BRect frame(Frame());
	rgb_color base = ui_color(B_MENU_BACKGROUND_COLOR);

	if (fBarView != NULL && fBarView->LaunchPad()) {
		// Beacon: the LaunchPad's Beacon menu button, a short Warp 3 text
		// button as wide as the tray: small bold label, the Beacon mark
		// (Grok art) beside it when there is room
		// the button is the menu bar's only item here: draw it over the
		// whole bar, not the item frame, which can be stale or partly
		// outside the bar between a resize and the next layout
		BRect bounds(menu->Bounds());
		frame = bounds;
		bool pressed = IsSelected();
		float shift = pressed ? 1 : 0;
		menu->PushState();
		rgb_color face = pressed ? tint_color(LaunchPadGrey(), 1.06)
			: LaunchPadGrey();
		rgb_color grey = LaunchPadGrey();
		if (LaunchPadDebug()) {
			BRegion clip;
			menu->GetClippingRegion(&clip);
			BRect item(Frame());
			BRect clipFrame(clip.Frame());
			LaunchPadLog("title Draw: bounds %.0f,%.0f-%.0f,%.0f item "
				"%.0f,%.0f-%.0f,%.0f clip %.0f,%.0f-%.0f,%.0f (%" B_PRId32
				" rects) pressed %d enabled %d hidden %d win %s",
				bounds.left, bounds.top, bounds.right, bounds.bottom,
				item.left, item.top, item.right, item.bottom,
				clipFrame.left, clipFrame.top, clipFrame.right,
				clipFrame.bottom, clip.CountRects(), pressed, IsEnabled(),
				menu->IsHidden(), menu->Window() != NULL
					? (menu->Window()->IsHidden() ? "hidden" : "shown")
					: "none");
		}
		DrawWarpPanel(menu, frame, !pressed, 2, 4, face, &grey, pressed);

		// fit the label to the button whatever the system font size: shrink
		// it until it fits inside the bevels, never below 7 pt; it is never
		// clipped away (seen blank on the Orange Pi RV)
		BFont font(be_bold_font);
		const char* label = "Beacon";
		float roomHeight = frame.Height() + 1 - 2 * 3;
		float roomWidth = frame.Width() + 1 - 2 * 4;
		for (int32 tries = 0; tries < 16; tries++) {
			font_height height;
			font.GetHeight(&height);
			if ((ceilf(height.ascent + height.descent) <= roomHeight
					&& font.StringWidth(label) <= roomWidth)
				|| font.Size() <= 7)
				break;
			font.SetSize(font.Size() - 0.5f);
		}
		// BView's SetFont, not BMenu's: BMenu::SetFont invalidates the
		// menu layout, so the next Draw lays out again, invalidates and
		// draws again, endlessly (hundreds of redraws a second, seen in
		// the debug log; on the slower Orange Pi RV the button was caught
		// half drawn or without its label)
		menu->BView::SetFont(&font);
		float textWidth = menu->StringWidth(label);
		const BBitmap* mark = LaunchPadIcon(kLPIconBeacon, 16);
		bool withMark = mark != NULL
			&& frame.Width() + 1 >= textWidth + 16 + 4 + 12;
		float contentWidth = textWidth + (withMark ? 16 + 4 : 0);
		float left = floorf(frame.left + (frame.Width() + 1 - contentWidth) / 2)
			+ shift;
		font_height fh;
		menu->GetFontHeight(&fh);
		if (withMark) {
			BRect markRect(0, 0, 15, 15);
			markRect.OffsetTo(left,
				floorf(frame.top + (frame.Height() - 15) / 2) + shift);
			menu->SetDrawingMode(B_OP_ALPHA);
			menu->SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);
			menu->DrawBitmap(mark, mark->Bounds(), markRect);
			left += 16 + 4;
		}
		// the classic wordmark colours: blue "Be", red "acon" (sampled from
		// data/artwork/beacon/deskbar_logo_252x88); text, so it stays crisp
		// at this size where the scaled-down logo art would blur
		menu->SetDrawingMode(B_OP_OVER);
		menu->SetLowColor(face);
		BPoint baseline(std::max(left, frame.left + 3),
			floorf(frame.top + (frame.Height() + 1 + fh.ascent - fh.descent)
				/ 2) + shift);
		// whatever the font, the baseline stays inside the button
		baseline.y = std::min(baseline.y, frame.bottom - 2);
		menu->SetHighColor(0, 67, 180);
		menu->DrawString("Be", baseline);
		baseline.x += menu->StringWidth("Be");
		menu->SetHighColor(230, 0, 11);
		menu->DrawString("acon", baseline);
		if (LaunchPadDebug()) {
			font_family family;
			font_style style;
			font.GetFamilyAndStyle(&family, &style);
			LaunchPadLog("title label: \"%s %s\" %.1f pt asc %.1f desc %.1f "
				"width %.1f at %.1f,%.1f face %d,%d,%d", family, style,
				font.Size(), fh.ascent, fh.descent, textWidth, baseline.x,
				baseline.y, face.red, face.green, face.blue);
		}
		menu->PopState();
		return;
	}

	menu->PushState();

	BRect windowBounds = menu->Window()->Bounds();
	if (frame.right > windowBounds.right)
		frame.right = windowBounds.right;

	// fill in background
	if (IsSelected()) {
		be_control_look->DrawMenuItemBackground(menu, frame, frame, base,
			BControlLook::B_ACTIVATED);
	} else
		be_control_look->DrawButtonBackground(menu, frame, frame, base);

	menu->MovePenTo(ContentLocation());
	DrawContent();

	menu->PopState();
}


void
TBarMenuTitle::DrawContent()
{
	if (fInitStatus != B_OK)
		return;

	BMenu* menu = Menu();
	if (menu == NULL)
		return;

	menu->SetDrawingMode(B_OP_ALPHA);

	// Beacon: both themes show the Beacon logo, centred (user 2026-12-18:
	// "Original Haiku" keeps Haiku's layout but the button says Beacon).
	// fLeafIcon is only the fallback when the Beacon art is missing.
	const BBitmap* icon = fIcon;

	const BRect frame(Frame());
	BRect iconRect(icon->Bounds().OffsetToCopy(frame.LeftTop()));

	float widthOffset = rintf((frame.Width() - iconRect.Width()) / 2);
	float heightOffset = rintf((frame.Height() - iconRect.Height()) / 2);

	iconRect.OffsetBy(widthOffset, heightOffset);

	// clip to menu item frame
	if (iconRect.Width() > frame.Width()) {
		float diff = iconRect.Width() - frame.Width();
		BRect mask(iconRect.InsetByCopy(floorf(diff / 2), 0));
		BRegion clipping(mask);
		menu->ConstrainClippingRegion(&clipping);
	}

	menu->DrawBitmapAsync(icon, iconRect);
	menu->ConstrainClippingRegion(NULL);
}


status_t
TBarMenuTitle::Invoke(BMessage* message)
{
	if (fInitStatus != B_OK || fBarView == NULL)
		return fInitStatus;

	BLooper* looper = fBarView->Looper();
	if (looper->Lock()) {
		// tell barview to add the refs to the deskbar menu
		fBarView->HandleDeskbarMenu(NULL);
		looper->Unlock();
	}

	return BMenuItem::Invoke(message);
}
