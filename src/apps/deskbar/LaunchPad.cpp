/*
 * Copyright 2026, Beacon contributors.
 * Distributed under the terms of the MIT License.
 *
 * Beacon: the LaunchPad for Deskbar, Warp 3 look, Dock behaviour (see
 * LaunchPad.h).
 * All icons are Beacon's own art (Grok image_gen, data/artwork/beacon-warp);
 * only bevels, separators and tabs are drawn here.
 */


#include "LaunchPad.h"

#include <math.h>
#include <stdio.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <syslog.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>

#include <Alert.h>
#include <AppFileInfo.h>
#include <Application.h>
#include <Bitmap.h>
#include <Catalog.h>
#include <Directory.h>
#include <Entry.h>
#include <File.h>
#include <FindDirectory.h>
#include <Font.h>
#include <MenuItem.h>
#include <MessageRunner.h>
#include <NodeInfo.h>
#include <Path.h>
#include <image.h>
#include <PopUpMenu.h>
#include <Region.h>
#include <Roster.h>
#include <Screen.h>

#include <WindowInfo.h>
#include <WindowPrivate.h>
#include <tracker_private.h>
#include "FSUtils.h"

#include "BarApp.h"
#include "BarMenuBar.h"
#include "BarView.h"
#include "DeskbarUtils.h"
#include "PreferencesWindow.h"
#include "ResourceSet.h"
#include "icons.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "LaunchPad"


// a new file for the Dock-style pad: the Warp-style "launchpad" file of
// the first LaunchPad is left alone
static const char* kLaunchPadFile = "launchpad_dock";
static const char* kScreenBlankerSignature
	= "application/x-vnd.Haiku.screenblanker";

static const char* kIconNames[kLPIconCount] = {
	"lockup", "find", "shredder", "windowlist", "shutdown", "programs",
	"program", "setup", "drawer_up", "drawer_down", "home", "help",
	"beacon", "terminal", "shredder_full", "running", "app_default",
	"page_left", "page_right"
};

static BBitmap* sIcons[kLPIconCount][2];


//	#pragma mark - icons and drawing helpers


const BBitmap*
LaunchPadIcon(int32 which, int32 size)
{
	if (which < 0 || which >= kLPIconCount)
		return NULL;

	// the large art is 40 px (cut from the Grok sheets, launchpad_v3)
	int32 slot = size <= 16 ? 1 : 0;
	int32 side = slot == 1 ? 16 : 40;
	if (sIcons[which][slot] != NULL)
		return sIcons[which][slot];

	size_t dataSize;
	const void* data = AppResSet()->FindResource('RAWT',
		R_LaunchPadIconBase + which * 2 + slot, &dataSize);
	if (data == NULL || dataSize != (size_t)side * side * 4)
		return NULL;

	BBitmap* icon = new BBitmap(BRect(0, 0, side - 1, side - 1), B_RGBA32);
	if (icon->InitCheck() != B_OK) {
		delete icon;
		return NULL;
	}
	for (int32 y = 0; y < side; y++) {
		memcpy((uint8*)icon->Bits() + y * icon->BytesPerRow(),
			(const uint8*)data + y * side * 4, side * 4);
	}
	sIcons[which][slot] = icon;
	return icon;
}


int32
LaunchPadIconByName(const char* name)
{
	if (name == NULL)
		return -1;
	for (int32 i = 0; i < kLPIconCount; i++) {
		if (strcmp(kIconNames[i], name) == 0)
			return i;
	}
	return -1;
}


rgb_color
LaunchPadGrey()
{
	// the Warp 3 panel grey
	return make_color(204, 204, 204);
}


bool
LaunchPadDebug()
{
	static bigtime_t sChecked = 0;
	static bool sOn = false;
	bigtime_t now = system_time();
	if (sChecked == 0 || now - sChecked > 2000000) {
		sChecked = now;
		sOn = getenv("BEACON_LAUNCHPAD_DEBUG") != NULL;
		BPath path;
		if (!sOn && find_directory(B_USER_SETTINGS_DIRECTORY, &path) == B_OK
			&& path.Append("deskbar/launchpad_debug") == B_OK) {
			sOn = BEntry(path.Path()).Exists();
		}
	}
	return sOn;
}


void
LaunchPadLog(const char* format, ...)
{
	if (!LaunchPadDebug())
		return;
	char buffer[512];
	va_list args;
	va_start(args, format);
	vsnprintf(buffer, sizeof(buffer), format, args);
	va_end(args);
	syslog(LOG_NOTICE, "LaunchPad[%.3f]: %s",
		system_time() / 1000000.0, buffer);
}


void
DrawWarpBevel(BView* view, BRect frame, bool raised, int32 width)
{
	// Warp 3 chrome: a ramp of greys, outermost step first. Raised: light
	// top-left, dark bottom-right with a near-black outer edge; sunken is
	// the same turned round.
	static const uint8 kRaisedLight[3] = { 255, 255, 232 };
	static const uint8 kRaisedDark[3] = { 64, 128, 160 };
	static const uint8 kSunkenDark[3] = { 128, 64, 160 };
	static const uint8 kSunkenLight[3] = { 255, 232, 216 };

	width = std::max((int32)1, std::min(width, (int32)3));
	view->BeginLineArray(width * 4);
	for (int32 i = 0; i < width; i++) {
		uint8 tl = raised ? kRaisedLight[i] : kSunkenDark[i];
		uint8 br = raised ? kRaisedDark[i] : kSunkenLight[i];
		if (width == 1 && !raised)
			tl = 128;
		rgb_color topLeft = make_color(tl, tl, tl);
		rgb_color bottomRight = make_color(br, br, br);
		view->AddLine(frame.LeftBottom(), frame.LeftTop(), topLeft);
		view->AddLine(frame.LeftTop(), frame.RightTop(), topLeft);
		view->AddLine(BPoint(frame.right, frame.top + 1), frame.RightBottom(),
			bottomRight);
		view->AddLine(frame.RightBottom(), BPoint(frame.left + 1, frame.bottom),
			bottomRight);
		frame.InsetBy(1, 1);
	}
	view->EndLineArray();
}


/*!	Fills a round rect with grey-scale antialiased corners. app_server's
	own curves follow the subpixel (LCD) font setting and leave coloured
	fringes on grey chrome, so the corners are computed here: each corner
	pixel gets its coverage (4 x 4 samples) as alpha, blended in B_OP_ALPHA.
*/
void
FillWarpRoundRect(BView* view, BRect rect, float radius, rgb_color color)
{
	int32 left = (int32)rect.left, top = (int32)rect.top;
	int32 right = (int32)rect.right, bottom = (int32)rect.bottom;
	int32 r = (int32)std::max(0.0f, std::min(radius,
		floorf(std::min(rect.Width() + 1, rect.Height() + 1) / 2)));

	view->PushState();
	view->SetDrawingMode(B_OP_ALPHA);
	view->SetBlendingMode(B_CONSTANT_ALPHA, B_ALPHA_OVERLAY);
	color.alpha = 255;
	view->SetHighColor(color);
	if (r == 0) {
		view->FillRect(rect);
		view->PopState();
		return;
	}
	view->FillRect(BRect(left + r, top, right - r, bottom));
	view->FillRect(BRect(left, top + r, left + r - 1, bottom - r));
	view->FillRect(BRect(right - r + 1, top + r, right, bottom - r));

	// the four corners: circle centres in continuous coordinates
	const float cx[4] = { (float)left + r, (float)right + 1 - r,
		(float)left + r, (float)right + 1 - r };
	const float cy[4] = { (float)top + r, (float)top + r,
		(float)bottom + 1 - r, (float)bottom + 1 - r };
	const int32 x0[4] = { left, right - r + 1, left, right - r + 1 };
	const int32 y0[4] = { top, top, bottom - r + 1, bottom - r + 1 };
	for (int32 c = 0; c < 4; c++) {
		for (int32 y = y0[c]; y < y0[c] + r; y++) {
			int32 runStart = -1;
			for (int32 x = x0[c]; x <= x0[c] + r; x++) {
				int32 inside = 0;
				if (x < x0[c] + r) {
					for (int32 sy = 0; sy < 4; sy++) {
						for (int32 sx = 0; sx < 4; sx++) {
							float dx = x + (sx + 0.5f) / 4 - cx[c];
							float dy = y + (sy + 0.5f) / 4 - cy[c];
							if (dx * dx + dy * dy <= (float)r * r)
								inside++;
						}
					}
				}
				if (inside == 16) {
					if (runStart < 0)
						runStart = x;
					continue;
				}
				if (runStart >= 0) {
					color.alpha = 255;
					view->SetHighColor(color);
					view->FillRect(BRect(runStart, y, x - 1, y));
					runStart = -1;
				}
				if (inside > 0) {
					color.alpha = (uint8)(inside * 255 / 16);
					view->SetHighColor(color);
					view->FillRect(BRect(x, y, x, y));
				}
			}
		}
	}
	view->PopState();
}


void
DrawWarpPanel(BView* view, BRect frame, bool raised, int32 width,
	float radius, rgb_color face, const rgb_color* outside, bool rim)
{
	// The bevel as nested round rects: each step fills the whole shape in
	// its bottom-right shade, then the shape one pixel short on the right
	// and bottom in its top-left shade, so light and dark meet in the
	// corners like a real moulded edge. app_server antialiases the curves;
	// B_OP_OVER blends their edge pixels with what is already there.
	static const uint8 kRaisedLight[3] = { 255, 255, 232 };
	static const uint8 kRaisedDark[3] = { 64, 128, 160 };
	static const uint8 kSunkenDark[3] = { 128, 64, 160 };
	static const uint8 kSunkenLight[3] = { 255, 232, 216 };

	width = std::max((int32)1, std::min(width, (int32)3));
	view->PushState();
	if (outside != NULL) {
		view->SetHighColor(*outside);
		view->FillRect(frame);
	}
	for (int32 i = 0; i < width; i++) {
		uint8 tl = raised ? kRaisedLight[i] : kSunkenDark[i];
		uint8 br = raised ? kRaisedDark[i] : kSunkenLight[i];
		if (width == 1 && !raised)
			tl = 128;
		if (rim && i == 0)
			tl = br = 0;
		float r = std::max(1.0f, radius - i);
		FillWarpRoundRect(view, frame, r, make_color(br, br, br));
		FillWarpRoundRect(view, BRect(frame.left, frame.top, frame.right - 1,
			frame.bottom - 1), r, make_color(tl, tl, tl));
		frame.InsetBy(1, 1);
	}
	float r = std::max(1.0f, radius - width);
	FillWarpRoundRect(view, frame, r, face);
	view->PopState();
}


rgb_color
LaunchPadDesktopColor(BView* view)
{
	// Haiku windows have no shape, so a rounded window corner is blended
	// with the desktop colour (see FINDINGS)
	if (view->Window() != NULL)
		return BScreen(view->Window()).DesktopColor();
	return BScreen().DesktopColor();
}


const BBitmap*
LaunchPadMirroredIcon(int32 which, int32 size)
{
	// the left page arrow is the right one (Grok art) turned round
	static BBitmap* sMirrored[kLPIconCount][2];
	int32 slot = size <= 16 ? 1 : 0;
	if (which < 0 || which >= kLPIconCount)
		return NULL;
	if (sMirrored[which][slot] != NULL)
		return sMirrored[which][slot];
	const BBitmap* icon = LaunchPadIcon(which, size);
	if (icon == NULL)
		return NULL;
	BBitmap* mirrored = new BBitmap(icon->Bounds(), B_RGBA32);
	int32 width = icon->Bounds().IntegerWidth() + 1;
	int32 height = icon->Bounds().IntegerHeight() + 1;
	for (int32 y = 0; y < height; y++) {
		const uint32* from = (const uint32*)((const uint8*)icon->Bits()
			+ y * icon->BytesPerRow());
		uint32* to = (uint32*)((uint8*)mirrored->Bits()
			+ y * mirrored->BytesPerRow());
		for (int32 x = 0; x < width; x++)
			to[x] = from[width - 1 - x];
	}
	sMirrored[which][slot] = mirrored;
	return mirrored;
}


void
DrawWarpGroove(BView* view, BRect frame)
{
	// a deep etched groove: two dark lines, then two light ones
	static const uint8 kShades[4] = { 128, 96, 255, 232 };
	bool vertical = frame.Width() <= frame.Height();
	float length = vertical ? frame.Height() : frame.Width();
	if (length < 1)
		return;

	view->BeginLineArray(4);
	for (int32 i = 0; i < 4; i++) {
		rgb_color color = make_color(kShades[i], kShades[i], kShades[i]);
		if (vertical) {
			float x = frame.left + i;
			view->AddLine(BPoint(x, frame.top), BPoint(x, frame.bottom),
				color);
		} else {
			float y = frame.top + i;
			view->AddLine(BPoint(frame.left, y), BPoint(frame.right, y),
				color);
		}
	}
	view->EndLineArray();
}


LPMetrics::LPMetrics()
{
	desk_settings* settings = static_cast<TBarApp*>(be_app)->Settings();
	bool small = settings->lpSmallIcons;
	labels = settings->lpLabels;
	iconSize = small ? 16 : 40;
	bevel = small ? 2 : 3;
	// no drawer tabs any more (a click on a running app opens its window
	// list); tabHeight is only the room above the objects for the wells
	tabBarHeight = 0;
	tabHeight = 4;
	gap = 3;
	lampSize = small ? 5 : 7;
	arrowWidth = small ? 16 : 22;
	separatorWidth = 14;
	wellInset = 4;
	radius = small ? 3 : 4;

	BFont font(be_plain_font);
	font.SetSize(std::max(9.0f, roundf(be_plain_font->Size() * 0.85f)));
	font_height fh;
	font.GetHeight(&fh);
	float textHeight = ceilf(fh.ascent + fh.descent);

	// snug, like Warp's: ~4 px from the bevel to the icon, the label right
	// under it; the running lamp sits in the top-right corner
	buttonWidth = labels ? (small ? 54 : 68) : iconSize + 2 * (bevel + 5);
	iconTop = bevel + (small ? 3 : 4);
	buttonHeight = iconTop + iconSize + (labels ? textHeight : 2) + 1
		+ bevel;
}


static void
SetLabelFont(BView* view)
{
	BFont font(be_plain_font);
	font.SetSize(std::max(9.0f, roundf(be_plain_font->Size() * 0.85f)));
	view->SetFont(&font);
}


static void
DrawLamp(BView* view, BRect lampRect, bool lit)
{
	// a sunken ring with the green lamp (Grok art) set into it
	BRect ring(lampRect.InsetByCopy(-1, -1));
	DrawWarpPanel(view, ring, false, 1, floorf((ring.Width() + 1) / 2),
		tint_color(LaunchPadGrey(), 1.1), NULL);
	if (!lit)
		return;

	const BBitmap* lamp = LaunchPadIcon(kLPIconRunning, 16);
	if (lamp == NULL)
		return;
	view->SetDrawingMode(B_OP_ALPHA);
	view->SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);
	view->DrawBitmap(lamp, lamp->Bounds(), lampRect, B_FILTER_BITMAP_BILINEAR);
}


void
DrawLaunchPadObject(BView* view, BRect frame, const BBitmap* icon,
	const char* label, const LPMetrics& metrics, bool pressed, bool running,
	bool hover, float lift, bool lampLit)
{
	view->PushState();

	rgb_color face = LaunchPadGrey();
	if (pressed)
		face = tint_color(face, 1.06);
	else if (hover)
		face = tint_color(face, 0.85);
	rgb_color grey = LaunchPadGrey();
	// pressed: sunk in, with a dark rim like Warp's pushed button
	DrawWarpPanel(view, frame, !pressed, (int32)metrics.bevel, metrics.radius,
		face, &grey, pressed);

	float shift = pressed ? 1 : 0;
	view->SetDrawingMode(B_OP_ALPHA);
	view->SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);
	if (icon != NULL) {
		BRect iconRect(0, 0, metrics.iconSize - 1, metrics.iconSize - 1);
		iconRect.OffsetTo(
			floorf(frame.left + (frame.Width() - metrics.iconSize) / 2) + shift,
			frame.top + metrics.iconTop + shift - roundf(lift));
		BRegion clip(frame.InsetByCopy(metrics.bevel, metrics.bevel));
		view->ConstrainClippingRegion(&clip);
		view->DrawBitmap(icon, icon->Bounds(), iconRect);
		view->ConstrainClippingRegion(NULL);
	}

	float textBottom = frame.top + metrics.iconTop + metrics.iconSize - 1;
	if (metrics.labels && label != NULL) {
		BString text(label);
		SetLabelFont(view);
		view->TruncateString(&text, B_TRUNCATE_END,
			frame.Width() - 2 * metrics.bevel - 2);
		font_height fh;
		view->GetFontHeight(&fh);
		float width = view->StringWidth(text.String());
		view->SetHighColor(0, 0, 0);
		view->SetLowColor(face);
		view->SetDrawingMode(B_OP_OVER);
		view->DrawString(text.String(),
			BPoint(floorf(frame.left + (frame.Width() - width) / 2) + shift,
				textBottom + 1 + ceilf(fh.ascent) + shift));
	}

	if (running) {
		// tucked into the top-right corner, beside the icon
		BRect lampRect(0, 0, metrics.lampSize - 1, metrics.lampSize - 1);
		lampRect.OffsetTo(
			frame.right - metrics.bevel - 2 - metrics.lampSize + shift,
			frame.top + metrics.bevel + 2 + shift);
		DrawLamp(view, lampRect, lampLit);
	}

	view->PopState();
}


void
DrawLaunchPadBar(BView* view, BRect frame, const LPMetrics& metrics,
	bool arrow, bool open)
{
	// the drawer bar over an object: blank for an app that is not running
	rgb_color grey = LaunchPadGrey();
	rgb_color face = open ? tint_color(grey, 1.06) : grey;
	DrawWarpPanel(view, frame, !open, 2, std::min(metrics.radius,
		floorf(frame.Height() / 2)), face, &grey);
	if (!arrow)
		return;

	const BBitmap* art = LaunchPadIcon(
		open ? kLPIconDrawerDown : kLPIconDrawerUp, 40);
	if (art == NULL)
		return;
	view->PushState();
	// the arrow art fills the middle 60% of its square
	float shift = open ? 1 : 0;
	float side = std::max(6.0f, floorf((frame.Height() - 4) / 0.6f));
	BRect target(0, 0, side - 1, side - 1);
	target.OffsetTo(floorf(frame.left + (frame.Width() - side) / 2) + shift,
		floorf(frame.top + (frame.Height() - side) / 2) + shift);
	BRegion clip(frame.InsetByCopy(2, 2));
	view->ConstrainClippingRegion(&clip);
	view->SetDrawingMode(B_OP_ALPHA);
	view->SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);
	view->DrawBitmap(art, art->Bounds(), target, B_FILTER_BITMAP_BILINEAR);
	view->PopState();
}


void
DrawLaunchPadButton(BView* view, BRect frame, LPItem* item,
	const LPMetrics& metrics, bool pressed)
{
	const BBitmap* icon = item != NULL ? item->Icon((int32)metrics.iconSize)
		: LaunchPadIcon(kLPIconBeacon, (int32)metrics.iconSize);
	BString label = item != NULL ? item->Label() : BString("Beacon");
	DrawLaunchPadObject(view, frame, icon, label.String(), metrics, pressed,
		false);
}


//	#pragma mark - LPItem


LPItem::LPItem(int32 kind, const char* path, const char* label,
	const char* iconName)
	:
	fKind(kind),
	fPath(path),
	fLabel(label),
	fIconName(iconName),
	fSignatureChecked(false),
	fNodeChecked(false),
	fLauncherChecked(false)
{
	fIcon[0] = fIcon[1] = NULL;
}


LPItem::~LPItem()
{
	delete fIcon[0];
	delete fIcon[1];
}


LPItem*
LPItem::Instantiate(const BMessage* archive)
{
	int32 kind;
	if (archive->FindInt32("kind", &kind) != B_OK)
		return NULL;

	LPItem* item = new LPItem(kind, archive->GetString("path", NULL),
		archive->GetString("label", NULL), archive->GetString("icon", NULL));
	const char* signature;
	if (archive->FindString("signature", &signature) == B_OK)
		item->SetSignature(signature);

	BMessage child;
	for (int32 i = 0; archive->FindMessage("drawer", i, &child) == B_OK; i++) {
		LPItem* drawerItem = Instantiate(&child);
		if (drawerItem != NULL)
			item->fDrawer.AddItem(drawerItem);
	}
	return item;
}


void
LPItem::Archive(BMessage* archive, bool withDrawer) const
{
	archive->AddInt32("kind", fKind);
	if (fPath.Length() > 0)
		archive->AddString("path", fPath);
	if (fLabel.Length() > 0)
		archive->AddString("label", fLabel);
	if (fIconName.Length() > 0)
		archive->AddString("icon", fIconName);
	if (fSignatureChecked && fSignature.Length() > 0)
		archive->AddString("signature", fSignature);

	if (!withDrawer)
		return;

	for (int32 i = 0; i < fDrawer.CountItems(); i++) {
		BMessage child;
		fDrawer.ItemAt(i)->Archive(&child, false);
		archive->AddMessage("drawer", &child);
	}
}


LPItem*
LPItem::Clone(bool withDrawer) const
{
	BMessage archive;
	Archive(&archive, withDrawer);
	return Instantiate(&archive);
}


BString
LPItem::Label() const
{
	switch (fKind) {
		case kLPLockup:
			return B_TRANSLATE("Lockup");
		case kLPFind:
			return B_TRANSLATE("Find");
		case kLPShredder:
			return B_TRANSLATE("Shredder");
		case kLPWindowList:
			return B_TRANSLATE("Window List");
		case kLPShutdown:
			return B_TRANSLATE("Shut down");
	}

	if (fLabel.Length() > 0)
		return fLabel;

	BEntry entry(fPath.String());
	char name[B_FILE_NAME_LENGTH];
	if (entry.GetName(name) == B_OK)
		return name;
	return fPath;
}


const BBitmap*
LPItem::Icon(int32 size)
{
	int32 builtin = -1;
	switch (fKind) {
		case kLPLockup:
			builtin = kLPIconLockup;
			break;
		case kLPFind:
			builtin = kLPIconFind;
			break;
		case kLPShredder:
			builtin = kLPIconShredder;
			break;
		case kLPWindowList:
			builtin = kLPIconWindowList;
			break;
		case kLPShutdown:
			builtin = kLPIconShutdown;
			break;
		default:
			builtin = LaunchPadIconByName(fIconName.String());
			break;
	}
	if (builtin >= 0)
		return LaunchPadIcon(builtin, size);

	int32 slot = size <= 16 ? 1 : 0;
	if (fIcon[slot] == NULL) {
		BBitmap* icon = new BBitmap(BRect(0, 0, size - 1, size - 1),
			B_RGBA32);
		entry_ref ref;
		if (icon->InitCheck() != B_OK
			|| get_ref_for_path(fPath.String(), &ref) != B_OK
			|| BNodeInfo::GetTrackerIcon(&ref, icon, (icon_size)size)
				!= B_OK) {
			delete icon;
			return LaunchPadIcon(kLPIconAppDefault, size);
		}
		fIcon[slot] = icon;
	}
	return fIcon[slot];
}


bool
LPItem::IsApplication() const
{
	if (fKind != kLPFile)
		return false;

	BNode node(fPath.String());
	BNodeInfo info(&node);
	char type[B_MIME_TYPE_LENGTH];
	if (info.InitCheck() != B_OK)
		return false;
	if (info.GetType(type) == B_OK)
		return strcmp(type, B_APP_MIME_TYPE) == 0;

	// no type yet (a program that was never mimeset, as some ports are):
	// an executable regular file counts as a program
	struct stat st;
	return node.GetStat(&st) == B_OK && S_ISREG(st.st_mode)
		&& (st.st_mode & S_IXUSR) != 0;
}


bool
LPItem::GetExecutableNode(node_ref* _node)
{
	if (!fNodeChecked) {
		fNodeChecked = true;
		BEntry entry(fPath.String(), true);
		if (entry.GetNodeRef(&fNode) != B_OK)
			fNode = node_ref();
	}
	*_node = fNode;
	return fNode.device >= 0 && fNode.node > 0;
}


bool
LPItem::IsLauncherScript() const
{
	if (fKind != kLPFile)
		return false;
	BEntry entry(fPath.String(), true);
	struct stat st;
	if (entry.GetStat(&st) != B_OK || !S_ISREG(st.st_mode)
		|| (st.st_mode & S_IXUSR) == 0) {
		return false;
	}
	BFile file(&entry, B_READ_ONLY);
	char magic[4];
	if (file.Read(magic, 4) != 4)
		return false;
	return magic[0] == '#' && magic[1] == '!';
}


/*!	A launcher script lives in its program's folder and starts the real
	program from there (Netfarer: /boot/system/apps/Netfarer/Netfarer execs
	.../Netfarer/netfarer/Netfarer). Its running teams are any whose
	executable lies in that folder. The folder counts only when it is named
	like the script, so a script in a shared folder (apps, bin, home) never
	claims everything in it; a "be:launchpad:team_path" string attribute on
	the script or its folder names the folder outright.
*/
BString
LPItem::LauncherFolder()
{
	if (fLauncherChecked)
		return fLauncherFolder;
	fLauncherChecked = true;
	fLauncherFolder = "";
	if (!IsLauncherScript())
		return fLauncherFolder;

	BEntry entry(fPath.String(), true);
	BPath script;
	if (entry.GetPath(&script) != B_OK)
		return fLauncherFolder;
	BPath folder;
	if (script.GetParent(&folder) != B_OK)
		return fLauncherFolder;

	BString hint;
	BNode scriptNode(script.Path());
	BNode folderNode(folder.Path());
	if (scriptNode.ReadAttrString("be:launchpad:team_path", &hint) != B_OK
		&& folderNode.ReadAttrString("be:launchpad:team_path", &hint)
			!= B_OK) {
		hint = "";
	}
	if (hint.Length() > 0) {
		BEntry hinted(hint.String(), true);
		BPath hintedPath;
		if (hinted.GetPath(&hintedPath) == B_OK)
			fLauncherFolder = hintedPath.Path();
	} else if (strcasecmp(folder.Leaf(), script.Leaf()) == 0)
		fLauncherFolder = folder.Path();

	if (fLauncherFolder.Length() > 0 && !fLauncherFolder.EndsWith("/"))
		fLauncherFolder << "/";
	return fLauncherFolder;
}


void
LPItem::Recheck()
{
	if (fSignature.Length() == 0)
		fSignatureChecked = false;
	if (fNode.node <= 0)
		fNodeChecked = false;
	if (fLauncherFolder.Length() == 0)
		fLauncherChecked = false;
}


BString
LPItem::Signature()
{
	// what a running application of this object would be known by;
	// empty for documents and folders (unless set, as for Home)
	if (!fSignatureChecked) {
		fSignatureChecked = true;
		if (IsApplication()) {
			BFile file(fPath.String(), B_READ_ONLY);
			BAppFileInfo info(&file);
			char signature[B_MIME_TYPE_LENGTH];
			if (info.InitCheck() == B_OK
				&& info.GetSignature(signature) == B_OK) {
				fSignature = signature;
			}
		}
	}
	return fSignature;
}


bool
LPItem::Exists() const
{
	if (fKind != kLPFile)
		return true;
	BEntry entry(fPath.String());
	return entry.Exists();
}


//	#pragma mark - LPRunningApp


LPRunningApp::LPRunningApp()
	:
	hasNode(false)
{
	icon[0] = icon[1] = NULL;
}


LPRunningApp::~LPRunningApp()
{
	delete icon[0];
	delete icon[1];
}


const BBitmap*
LPRunningApp::Icon(int32 size)
{
	int32 slot = size <= 16 ? 1 : 0;
	if (icon[slot] == NULL) {
		int32 side = slot == 1 ? 16 : size;
		BBitmap* bitmap = new BBitmap(BRect(0, 0, side - 1, side - 1),
			B_RGBA32);
		entry_ref ref;
		if (bitmap->InitCheck() != B_OK
			|| get_ref_for_path(path.String(), &ref) != B_OK
			|| BNodeInfo::GetTrackerIcon(&ref, bitmap, (icon_size)side)
				!= B_OK) {
			delete bitmap;
			return LaunchPadIcon(kLPIconAppDefault, size);
		}
		icon[slot] = bitmap;
	}
	return icon[slot];
}


//	#pragma mark - window drawer


struct LPWindowEntry {
	team_id		team;
	int32		token;
	BString		name;
	bool		minimized;
};

typedef BObjectList<LPWindowEntry, true> LPWindowList;


/*!	The windows of all teams of \a app, as the Window List shows them:
	normal windows, shown or minimized. Windows the application itself
	hides (file panels and the like) are left out; on Beacon a user hides a
	window by minimizing it.
*/
static void
GetAppWindows(LPRunningApp* app, LPWindowList& list)
{
	for (int32 i = 0; i < app->teams.CountItems(); i++) {
		team_id team = (team_id)(addr_t)app->teams.ItemAt(i);
		int32 count = 0;
		int32* tokens = get_token_list(team, &count);
		if (tokens == NULL)
			continue;
		for (int32 j = 0; j < count; j++) {
			client_window_info* info = get_window_info(tokens[j]);
			if (info == NULL)
				continue;
			if ((info->feel == B_NORMAL_WINDOW_FEEL
					|| info->feel == kWindowScreenFeel)
				&& info->show_hide_level <= 0 && info->name[0] != '\0') {
				LPWindowEntry* entry = new LPWindowEntry;
				entry->team = team;
				entry->token = info->server_token;
				entry->name = info->name;
				entry->minimized = info->is_mini;
				list.AddItem(entry);
			}
			free(info);
		}
		free(tokens);
	}
}


static const float kDrawerMargin = 4;
static const float kDrawerHeaderGap = 6;


class TDrawerView : public BView {
public:
								TDrawerView(BMessenger pad);
	virtual						~TDrawerView();

	virtual	void				AttachedToWindow();
	virtual	void				Draw(BRect updateRect);
	virtual	void				MouseDown(BPoint where);
	virtual	void				MouseMoved(BPoint where, uint32 transit,
									const BMessage* dragMessage);
	virtual	void				GetPreferredSize(float* width, float* height);

			// takes ownership of entries; returns true if anything changed
			bool				SetEntries(LPWindowList* entries,
									const BBitmap* icon);

private:
			BRect				_RowFrame(int32 index) const;
			int32				_RowAt(BPoint where) const;
			float				_RowHeight() const;

			BMessenger			fPad;
			LPWindowList*		fEntries;
			BBitmap*			fIcon;
			BString				fSnapshot;
			int32				fHover;
};


class TDrawerWindow : public BWindow {
public:
	TDrawerWindow(BMessenger pad)
		:
		BWindow(BRect(0, 0, 10, 10), "LaunchPad drawer",
			B_NO_BORDER_WINDOW_LOOK, B_FLOATING_ALL_WINDOW_FEEL,
			B_NOT_MOVABLE | B_NOT_RESIZABLE | B_NOT_CLOSABLE | B_NOT_ZOOMABLE
				| B_NOT_MINIMIZABLE | B_WILL_ACCEPT_FIRST_CLICK
				| B_AVOID_FOCUS | B_ASYNCHRONOUS_CONTROLS)
	{
		fView = new TDrawerView(pad);
		AddChild(fView);
	}

	TDrawerView* View() const { return fView; }

private:
	TDrawerView* fView;
};


TDrawerView::TDrawerView(BMessenger pad)
	:
	BView(BRect(0, 0, 10, 10), "drawer", B_FOLLOW_LEFT_TOP, B_WILL_DRAW),
	fPad(pad),
	fEntries(new LPWindowList),
	fIcon(NULL),
	fHover(-1)
{
}


TDrawerView::~TDrawerView()
{
	delete fEntries;
	delete fIcon;
}


void
TDrawerView::AttachedToWindow()
{
	SetViewColor(B_TRANSPARENT_COLOR);
	SetLowColor(LaunchPadGrey());
	SetFont(be_plain_font);
}


bool
TDrawerView::SetEntries(LPWindowList* entries, const BBitmap* icon)
{
	BString snapshot;
	for (int32 i = 0; i < entries->CountItems(); i++) {
		LPWindowEntry* entry = entries->ItemAt(i);
		snapshot << entry->token << (entry->minimized ? "m" : "")
			<< entry->name << "\n";
	}
	delete fEntries;
	fEntries = entries;
	if (icon != NULL && fIcon == NULL)
		fIcon = new BBitmap(icon);

	if (snapshot == fSnapshot && Bounds().Width() > 10)
		return false;
	fSnapshot = snapshot;

	float width, height;
	GetPreferredSize(&width, &height);
	Window()->ResizeTo(width, height);
	ResizeTo(width, height);
	fHover = -1;
	Invalidate();
	return true;
}


float
TDrawerView::_RowHeight() const
{
	font_height fh;
	GetFontHeight(&fh);
	return std::max(20.0f, ceilf(fh.ascent + fh.descent) + 8);
}


void
TDrawerView::GetPreferredSize(float* width, float* height)
{
	BFont bold(be_bold_font);
	float textWidth = bold.StringWidth(B_TRANSLATE("Show all windows"));
	for (int32 i = 0; i < fEntries->CountItems(); i++) {
		textWidth = std::max(textWidth,
			StringWidth(fEntries->ItemAt(i)->name.String()));
	}
	// "Show all windows", then one row per window
	int32 rows = 1 + fEntries->CountItems();
	*width = std::min(360.0f, std::max(150.0f, textWidth + 16 + 26))
		+ 2 * kDrawerMargin - 1;
	*height = rows * _RowHeight() + kDrawerHeaderGap + 2 * kDrawerMargin - 1;
}


BRect
TDrawerView::_RowFrame(int32 index) const
{
	float rowHeight = _RowHeight();
	float top = kDrawerMargin + index * rowHeight
		+ (index > 0 ? kDrawerHeaderGap : 0);
	return BRect(kDrawerMargin, top, Bounds().right - kDrawerMargin,
		top + rowHeight - 1);
}


int32
TDrawerView::_RowAt(BPoint where) const
{
	for (int32 i = 0; i <= fEntries->CountItems(); i++) {
		if (_RowFrame(i).Contains(where))
			return i;
	}
	return -1;
}


void
TDrawerView::Draw(BRect updateRect)
{
	BRect bounds(Bounds());
	rgb_color desktop = LaunchPadDesktopColor(this);
	DrawWarpPanel(this, bounds, true, 3, 5, LaunchPadGrey(), &desktop);

	font_height fh;
	GetFontHeight(&fh);

	// row 0: "Show all windows" (what clicking the object used to do), an
	// etched line, then the windows
	{
		BRect row(_RowFrame(0));
		if (fHover == 0) {
			DrawWarpPanel(this, row, false, 1, 3,
				tint_color(LaunchPadGrey(), 1.12), NULL);
		}
		BFont bold(be_bold_font);
		SetFont(&bold);
		font_height bfh;
		GetFontHeight(&bfh);
		SetHighColor(0, 0, 0);
		SetDrawingMode(B_OP_OVER);
		DrawString(B_TRANSLATE("Show all windows"), BPoint(row.left + 26,
			floorf(row.top + (row.Height() + bfh.ascent - bfh.descent) / 2)
				+ 1));
		SetDrawingMode(B_OP_COPY);
		SetFont(be_plain_font);
		float y = row.bottom + 1 + floorf(kDrawerHeaderGap / 2) - 1;
		BeginLineArray(2);
		AddLine(BPoint(row.left + 2, y), BPoint(row.right - 2, y),
			make_color(128, 128, 128));
		AddLine(BPoint(row.left + 2, y + 1), BPoint(row.right - 2, y + 1),
			make_color(255, 255, 255));
		EndLineArray();
	}

	for (int32 i = 0; i < fEntries->CountItems(); i++) {
		LPWindowEntry* entry = fEntries->ItemAt(i);
		BRect row(_RowFrame(i + 1));
		if (!row.Intersects(updateRect))
			continue;

		if (i + 1 == fHover) {
			DrawWarpPanel(this, row, false, 1, 3,
				tint_color(LaunchPadGrey(), 1.12), NULL);
		}

		bool dim = entry->minimized;
		if (fIcon != NULL) {
			BRect iconRect(0, 0, 15, 15);
			iconRect.OffsetTo(row.left + 4,
				floorf(row.top + (row.Height() - 16) / 2));
			if (dim) {
				// minimized: the icon is drawn faded
				SetDrawingMode(B_OP_ALPHA);
				SetBlendingMode(B_CONSTANT_ALPHA, B_ALPHA_COMPOSITE);
				SetHighColor(0, 0, 0, 90);
			} else {
				SetDrawingMode(B_OP_ALPHA);
				SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);
			}
			DrawBitmap(fIcon, fIcon->Bounds(), iconRect);
			SetDrawingMode(B_OP_COPY);
		}

		BString label(entry->name);
		TruncateString(&label, B_TRUNCATE_MIDDLE, row.Width() - 30);
		if (dim)
			SetHighColor(118, 118, 118);
		else
			SetHighColor(0, 0, 0);
		SetDrawingMode(B_OP_OVER);
		DrawString(label.String(), BPoint(row.left + 26,
			floorf(row.top + (row.Height() + fh.ascent - fh.descent) / 2)
				+ 1));
		SetDrawingMode(B_OP_COPY);
	}
}


void
TDrawerView::MouseDown(BPoint where)
{
	int32 index = _RowAt(where);
	if (index < 0)
		return;
	if (index == 0) {
		fPad.SendMessage(kMsgLaunchPadShowAll);
		return;
	}

	LPWindowEntry* entry = fEntries->ItemAt(index - 1);
	BMessage message(kMsgLaunchPadWindow);
	message.AddInt32("team", entry->team);
	message.AddInt32("token", entry->token);
	fPad.SendMessage(&message);
}


void
TDrawerView::MouseMoved(BPoint where, uint32 transit,
	const BMessage* dragMessage)
{
	int32 hover = transit == B_EXITED_VIEW ? -1 : _RowAt(where);
	if (hover == fHover)
		return;
	if (fHover >= 0)
		Invalidate(_RowFrame(fHover));
	fHover = hover;
	if (fHover >= 0)
		Invalidate(_RowFrame(fHover));
}


//	#pragma mark - TLaunchPadView


static const int32 kAnimationSteps = 12;
static const bigtime_t kAnimationInterval = 16000;
	// 12 x 16 ms: a slide-up of about 200 ms
static const bigtime_t kPulseInterval = 50000;
	// fast enough to see a click elsewhere while the pad is popped up
static const bigtime_t kLaunchHop = 450000;
	// one hop of the launch feedback
static const bigtime_t kLaunchTimeout = 8000000;
static const int32 kDrawerSlideSteps = 8;
static const int32 kPopOutSteps = 10;
static const float kTabBarGap = 2;
	// 10 x 16 ms: the pop-out takes about 160 ms
static const float kPopOutDrop = 14;
static const bigtime_t kDrawerSlideInterval = 16000;
	// 8 x 16 ms: the drawer slides open in about 130 ms


TLaunchPadView::TLaunchPadView(TBarView* barView)
	:
	BView(BRect(0, 0, 10, 10), "LaunchPadView", B_FOLLOW_NONE, B_WILL_DRAW),
	fBarView(barView),
	fMaxWidth(0),
	fPage(0),
	fPageSize(0),
	fPageCount(1),
	fPressed(-1),
	fPressedInside(false),
	fDragging(false),
	fDrawer(NULL),
	fPulse(NULL),
	fAnimation(NULL),
	fAnimationStep(-1),
	fRaised(false),
	fShredderFull(false),
	fPulseCount(0),
	fAttachTime(0),
	fMenuRepaint(0),
	fLastButtons(0),
	fHover(-1),
	fHoverTab(-1),
	fLaunchStart(0),
	fLaunchWindows(0),
	fDrawerSlide(NULL),
	fDrawerSlideStep(-1),
	fDropIndex(-1),
	fAnimatingOut(false),
	fTabBar(0)
{
	_LoadItems();
}


TLaunchPadView::~TLaunchPadView()
{
	CloseDrawer();
	for (int32 i = 0; i < fSeparators.CountItems(); i++)
		delete (BRect*)fSeparators.ItemAt(i);
}


void
TLaunchPadView::AttachedToWindow()
{
	BView::AttachedToWindow();
	SetViewColor(LaunchPadGrey());
	SetLowColor(LaunchPadGrey());

	_UpdateShredder();
	_RefreshTeams();

	BMessage pulse(kMsgLaunchPadPulse);
	fPulse = new BMessageRunner(BMessenger(this), &pulse, kPulseInterval);
	fAttachTime = fMenuRepaint = system_time();
	Relayout();
}


void
TLaunchPadView::DetachedFromWindow()
{
	TBarApp::Unsubscribe(BMessenger(this));
	delete fPulse;
	fPulse = NULL;
	delete fAnimation;
	fAnimation = NULL;
	fAnimationStep = -1;
	delete fDrawerSlide;
	fDrawerSlide = NULL;
	fDrawerSlideStep = -1;
	BView::DetachedFromWindow();
}


void
TLaunchPadView::SetTabBar(float height)
{
	fTabBar = height;
}


BRect
TLaunchPadView::_BarFrame(int32 index) const
{
	Slot* slot = fSlots.ItemAt(index);
	if (slot == NULL || fMetrics.tabBarHeight <= 0
		|| (slot->type != kSlotDocked && slot->type != kSlotRunning)) {
		return BRect();
	}
	BRect frame(slot->frame);
	frame.top = fMetrics.wellInset;
	frame.bottom = frame.top + fMetrics.tabBarHeight - 1;
	return frame;
}


bool
TLaunchPadView::_SlotContains(int32 index, BPoint where) const
{
	if (_ButtonFrame(index).Contains(where))
		return true;
	// the bar over a running app opens its window list too
	BRect bar(_BarFrame(index));
	return bar.IsValid() && bar.Contains(where) && _AppForSlot(index) != NULL;
}


void
TLaunchPadView::SetMaxWidth(float width)
{
	fMaxWidth = width;
}


void
TLaunchPadView::Relayout()
{
	fMetrics = LPMetrics();
	if (fTabBar > 0) {
		// the drawer bar is back, only to bring the objects up to the
		// height of the Beacon stack beside them
		fMetrics.tabBarHeight = fTabBar;
		fMetrics.tabHeight = fMetrics.wellInset + fTabBar + kTabBarGap;
	}
	_LayoutSlots();
	float width, height;
	GetPreferredSize(&width, &height);
	ResizeTo(width, height);
	Invalidate();
	if (fDrawer != NULL)
		_UpdateDrawer();
}


void
TLaunchPadView::GetPreferredSize(float* width, float* height)
{
	// room below and right of the objects for the Shredder's well
	*width = 0;
	*height = fMetrics.tabHeight + fMetrics.buttonHeight + fMetrics.wellInset
		- 1;
	for (int32 i = 0; i < fSlots.CountItems(); i++)
		*width = std::max(*width, fSlots.ItemAt(i)->frame.right);
	*width += fMetrics.wellInset;
}


/*!	[docked objects] | [<] [a page of open apps] [>] | [Shredder]
	The docked objects and the Shredder never move while paging; the page
	holds as many open apps as fit in the screen width.
*/
void
TLaunchPadView::_LayoutSlots()
{
	fSlots.MakeEmpty();
	for (int32 i = 0; i < fSeparators.CountItems(); i++)
		delete (BRect*)fSeparators.ItemAt(i);
	fSeparators.MakeEmpty();

	fUndocked.MakeEmpty();
	for (int32 i = 0; i < fRunning.CountItems(); i++) {
		if (_DockedForApp(fRunning.ItemAt(i)) == NULL)
			fUndocked.AddItem(fRunning.ItemAt(i));
	}

	const float cellHeight = fMetrics.tabHeight + fMetrics.buttonHeight;
	const float step = fMetrics.buttonWidth + fMetrics.gap;
	const float arrowStep = fMetrics.arrowWidth + fMetrics.gap;
	const float separator = fMetrics.separatorWidth;
	float x = 0;

	struct Local {
		static void AddSlot(BObjectList<Slot, true>& slots, int32 type,
			int32 index, BRect frame)
		{
			Slot* slot = new Slot;
			slot->type = type;
			slot->index = index;
			slot->frame = frame;
			slots.AddItem(slot);
		}
	};

	for (int32 i = 0; i < fItems.CountItems(); i++) {
		Local::AddSlot(fSlots, kSlotDocked, i,
			BRect(x, 0, x + fMetrics.buttonWidth - 1, cellHeight - 1));
		x += step;
	}

	int32 count = fUndocked.CountItems();
	if (count > 0) {
		fSeparators.AddItem(new BRect(x + separator / 2 - 2,
			fMetrics.tabHeight - fMetrics.wellInset, x + separator / 2 + 1,
			cellHeight + fMetrics.wellInset - 1));
		x += separator;
	}

	float tail = separator + fMetrics.buttonWidth;
	if (fMaxWidth <= 0 || x + count * step + tail <= fMaxWidth) {
		fPage = 0;
		fPageCount = 1;
		fPageSize = count;
		for (int32 i = 0; i < count; i++) {
			Local::AddSlot(fSlots, kSlotRunning, i,
				BRect(x, 0, x + fMetrics.buttonWidth - 1, cellHeight - 1));
			x += step;
		}
	} else {
		float room = fMaxWidth - x - 2 * arrowStep - tail;
		fPageSize = std::max((int32)1, (int32)floorf((room + fMetrics.gap)
			/ step));
		fPageCount = (count + fPageSize - 1) / fPageSize;
		fPage = std::max((int32)0, std::min(fPage, fPageCount - 1));

		BRect arrow(x, fMetrics.tabHeight, x + fMetrics.arrowWidth - 1,
			cellHeight - 1);
		if (fPage > 0)
			Local::AddSlot(fSlots, kSlotPageLeft, -1, arrow);
		x += arrowStep;

		int32 first = fPage * fPageSize;
		int32 last = std::min(count, first + fPageSize);
		for (int32 i = first; i < last; i++) {
			float left = x + (i - first) * step;
			Local::AddSlot(fSlots, kSlotRunning, i,
				BRect(left, 0, left + fMetrics.buttonWidth - 1,
					cellHeight - 1));
		}
		// the page keeps its width, so the Shredder stays put
		x += fPageSize * step;

		arrow.OffsetTo(x, fMetrics.tabHeight);
		if (fPage < fPageCount - 1)
			Local::AddSlot(fSlots, kSlotPageRight, -1, arrow);
		x += arrowStep;
	}

	fSeparators.AddItem(new BRect(x + separator / 2 - 2,
		fMetrics.tabHeight - fMetrics.wellInset, x + separator / 2 + 1,
		cellHeight + fMetrics.wellInset - 1));
	x += separator;

	Local::AddSlot(fSlots, kSlotShredder, -1,
		BRect(x, 0, x + fMetrics.buttonWidth - 1, cellHeight - 1));
}


BRect
TLaunchPadView::_ButtonFrame(int32 index) const
{
	Slot* slot = fSlots.ItemAt(index);
	if (slot == NULL)
		return BRect();
	BRect frame(slot->frame);
	if (slot->type != kSlotPageLeft && slot->type != kSlotPageRight)
		frame.top += fMetrics.tabHeight;
	return frame;
}


BRect
TLaunchPadView::_TabStrip(int32 index) const
{
	Slot* slot = fSlots.ItemAt(index);
	if (slot == NULL)
		return BRect();
	BRect frame(slot->frame);
	frame.bottom = frame.top + fMetrics.tabHeight - 1;
	return frame;
}


int32
TLaunchPadView::_SlotAt(BPoint where) const
{
	for (int32 i = 0; i < fSlots.CountItems(); i++) {
		if (_SlotContains(i, where))
			return i;
	}
	return -1;
}


int32
TLaunchPadView::_DockIndexAt(BPoint where) const
{
	int32 index = 0;
	for (int32 i = 0; i < fSlots.CountItems(); i++) {
		Slot* slot = fSlots.ItemAt(i);
		if (slot->type == kSlotDocked
			&& where.x > slot->frame.left + slot->frame.Width() / 2) {
			index = slot->index + 1;
		}
	}
	return std::min(index, fItems.CountItems());
}


/*!	Is \a app the running copy of the docked \a item? By signature first
	(case ignored); else by the executable itself, since a program's
	registered signature need not match its file's (Qt ports such as
	Netfarer register "application/x-vnd.qt..." at run time and have no
	signature attribute), and the same program can be reached by
	different paths (links, package-links).
*/
bool
TLaunchPadView::_Matches(LPItem* item, LPRunningApp* app)
{
	if (item == NULL || app == NULL || item->Kind() != kLPFile)
		return false;

	BString signature = item->Signature();
	if (signature.Length() > 0 && app->signature.Length() > 0
		&& signature.ICompare(app->signature) == 0) {
		return true;
	}
	if (item->IsApplication() && app->hasNode) {
		node_ref node;
		if (item->GetExecutableNode(&node) && node == app->node)
			return true;
	}
	// a launcher script: any program running from its folder
	BString folder = item->LauncherFolder();
	return folder.Length() > 0 && app->resolvedPath.Length() > 0
		&& app->resolvedPath.StartsWith(folder);
}


LPRunningApp*
TLaunchPadView::_RunningFor(LPItem* item) const
{
	for (int32 i = 0; i < fRunning.CountItems(); i++) {
		if (_Matches(item, fRunning.ItemAt(i)))
			return fRunning.ItemAt(i);
	}
	return NULL;
}


LPItem*
TLaunchPadView::_DockedForApp(LPRunningApp* app) const
{
	for (int32 i = 0; i < fItems.CountItems(); i++) {
		if (_Matches(fItems.ItemAt(i), app))
			return fItems.ItemAt(i);
	}
	return NULL;
}


LPRunningApp*
TLaunchPadView::_AppForSlot(int32 index) const
{
	Slot* slot = fSlots.ItemAt(index);
	if (slot == NULL)
		return NULL;
	if (slot->type == kSlotDocked)
		return _RunningFor(fItems.ItemAt(slot->index));
	if (slot->type == kSlotRunning)
		return (LPRunningApp*)fUndocked.ItemAt(slot->index);
	return NULL;
}


bool
TLaunchPadView::_SlotHasDrawer(int32 slot) const
{
	return _AppForSlot(slot) != NULL;
}


void
TLaunchPadView::Draw(BRect updateRect)
{
	for (int32 i = 0; i < fSlots.CountItems(); i++) {
		Slot* slot = fSlots.ItemAt(i);
		if (!slot->frame.Intersects(updateRect))
			continue;
		bool pressed = i == fPressed && fPressedInside;
		BRect button(_ButtonFrame(i));

		switch (slot->type) {
			case kSlotPageLeft:
			case kSlotPageRight:
			{
				// a narrow raised button with the arrow art
				rgb_color face = LaunchPadGrey();
				if (pressed)
					face = tint_color(face, 1.06);
				else if (i == fHover)
					face = tint_color(face, 0.85);
				rgb_color grey = LaunchPadGrey();
				DrawWarpPanel(this, button, !pressed, 2, fMetrics.radius, face,
					&grey);
				const BBitmap* arrow = slot->type == kSlotPageLeft
					? LaunchPadMirroredIcon(kLPIconPageRight, 32)
					: LaunchPadIcon(kLPIconPageRight, 32);
				if (arrow == NULL)
					break;
				float side = fMetrics.arrowWidth - 2;
				BRect target(0, 0, side - 1, side - 1);
				target.OffsetTo(button.left + 1 + (pressed ? 1 : 0),
					floorf(button.top + (button.Height() - side) / 2)
						+ (pressed ? 1 : 0));
				SetDrawingMode(B_OP_ALPHA);
				SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);
				DrawBitmap(arrow, arrow->Bounds(), target,
					B_FILTER_BITMAP_BILINEAR);
				SetDrawingMode(B_OP_COPY);
				break;
			}

			case kSlotShredder:
			{
				// the Shredder sits in its own sunken well
				BRect well(button.InsetByCopy(-fMetrics.wellInset,
					-fMetrics.wellInset));
				well.top = 0;
				rgb_color grey = LaunchPadGrey();
				DrawWarpPanel(this, well, false, 2, fMetrics.radius + 1, grey,
					&grey);
				DrawLaunchPadObject(this, button,
					LaunchPadIcon(fShredderFull ? kLPIconShredderFull
						: kLPIconShredder, (int32)fMetrics.iconSize),
					B_TRANSLATE("Shredder"), fMetrics, pressed, false,
					i == fHover);
				break;
			}

			case kSlotDocked:
			case kSlotRunning:
			{
				LPRunningApp* app = _AppForSlot(i);
				// the object stays pushed in while its window list is open
				bool open = app != NULL && fDrawer != NULL
					&& fDrawerSignature.ICompare(app->signature) == 0;
				if (open)
					pressed = true;
				BRect bar(_BarFrame(i));
				if (bar.IsValid())
					DrawLaunchPadBar(this, bar, fMetrics, app != NULL, open);
				BString signature = slot->type == kSlotDocked
					? fItems.ItemAt(slot->index)->Signature()
					: app->signature;
				float lift = 0;
				bool lampLit = true;
				bool launching = fLaunchStart > 0
					&& ((signature.Length() > 0
							&& fLaunching.ICompare(signature) == 0)
						|| (fLaunchPath.Length() > 0
							&& slot->type == kSlotDocked
							&& fLaunchPath == fItems.ItemAt(slot->index)
								->Path()));
				if (launching) {
					// launch feedback: the icon hops while the app starts
					float t = (system_time() - fLaunchStart)
						/ (float)kLaunchHop;
					lift = 5 * fabsf(sinf(t * M_PI));
					lampLit = ((int32)(t * 2)) % 2 == 0;
				}
				if (slot->type == kSlotDocked) {
					LPItem* item = fItems.ItemAt(slot->index);
					DrawLaunchPadObject(this, button,
						item->Icon((int32)fMetrics.iconSize),
						item->Label().String(), fMetrics, pressed,
						app != NULL, i == fHover, lift, lampLit);
				} else {
					DrawLaunchPadObject(this, button,
						app->Icon((int32)fMetrics.iconSize),
						app->name.String(), fMetrics, pressed, true,
						i == fHover, lift, lampLit);
				}
				break;
			}
		}
	}

	for (int32 i = 0; i < fSeparators.CountItems(); i++)
		DrawWarpGroove(this, *(BRect*)fSeparators.ItemAt(i));

	if (fDropIndex >= 0) {
		// where a dragged object will be docked: a black bar with arrows
		BRect marker(_DropMarkerFrame(fDropIndex));
		float x = floorf((marker.left + marker.right) / 2);
		SetHighColor(0, 0, 0);
		FillRect(BRect(x - 1, marker.top + 4, x + 1, marker.bottom - 4));
		FillTriangle(BPoint(x - 4, marker.top), BPoint(x + 4, marker.top),
			BPoint(x, marker.top + 5));
		FillTriangle(BPoint(x - 4, marker.bottom),
			BPoint(x + 4, marker.bottom), BPoint(x, marker.bottom - 5));
	}
}


void
TLaunchPadView::MouseDown(BPoint where)
{
	uint32 buttons = 0;
	Window()->CurrentMessage()->FindInt32("buttons", (int32*)&buttons);

	if ((buttons & B_SECONDARY_MOUSE_BUTTON) != 0) {
		_ShowContextMenu(where, _SlotAt(where));
		return;
	}

	int32 index = _SlotAt(where);
	fPressed = index;
	fPressedInside = index >= 0;
	fDragging = false;
	fMouseDownWhere = where;
	if (index >= 0) {
		SetMouseEventMask(B_POINTER_EVENTS, B_LOCK_WINDOW_FOCUS);
		Invalidate(_ButtonFrame(index));
	}
}


void
TLaunchPadView::MouseMoved(BPoint where, uint32 transit,
	const BMessage* dragMessage)
{
	if (fPressed < 0 && !fDragging) {
		// a subtle light-up under the mouse; while something is dragged
		// over the pad: the object it would open with, or the marker
		// where it would be docked
		int32 hover = -1;
		int32 dropIndex = -1;
		bool inside = transit != B_EXITED_VIEW && transit != B_OUTSIDE_VIEW;
		if (inside && dragMessage == NULL)
			hover = _SlotAt(where);
		else if (inside && (dragMessage->what == kMsgLaunchPadDragItem
				|| dragMessage->HasRef("refs"))) {
			int32 target = _DropTarget(where, dragMessage, &dropIndex);
			if (target >= 0)
				hover = target;
		}
		_SetHover(hover, -1);
		_SetDropIndex(dropIndex);
		return;
	}
	if (fPressed < 0 || fDragging)
		return;

	Slot* slot = fSlots.ItemAt(fPressed);
	bool draggable = slot != NULL
		&& (slot->type == kSlotDocked || slot->type == kSlotRunning);
	if (draggable && (fabs(where.x - fMouseDownWhere.x) > 4
			|| fabs(where.y - fMouseDownWhere.y) > 4)) {
		BMessage drag(kMsgLaunchPadDragItem);
		drag.AddInt32("type", slot->type);
		drag.AddInt32("index", slot->index);
		const BBitmap* icon = NULL;
		if (slot->type == kSlotDocked)
			icon = fItems.ItemAt(slot->index)->Icon((int32)fMetrics.iconSize);
		else {
			LPRunningApp* app = (LPRunningApp*)fUndocked.ItemAt(slot->index);
			drag.AddString("signature", app->signature);
			icon = app->Icon((int32)fMetrics.iconSize);
		}
		if (icon != NULL) {
			DragMessage(&drag, new BBitmap(icon), B_OP_ALPHA,
				BPoint(fMetrics.iconSize / 2, fMetrics.iconSize / 2));
		} else
			DragMessage(&drag, _ButtonFrame(fPressed));
		fDragging = true;
		fPressedInside = false;
		Invalidate(_ButtonFrame(fPressed));
		return;
	}

	bool inside = _SlotContains(fPressed, where);
	if (inside != fPressedInside) {
		fPressedInside = inside;
		Invalidate(_ButtonFrame(fPressed));
	}
}


void
TLaunchPadView::MouseUp(BPoint where)
{
	int32 index = fPressed;
	bool inside = fPressedInside;
	bool dragging = fDragging;
	fPressed = -1;
	fPressedInside = false;
	fDragging = false;
	Slot* slot = fSlots.ItemAt(index);
	if (slot == NULL)
		return;

	Invalidate(_ButtonFrame(index));

	if (dragging) {
		// drag a docked object off the pad to take it off
		if (slot->type == kSlotDocked
			&& !ContainsScreenPoint(ConvertToScreen(where))) {
			_Remove(slot->index);
		}
		return;
	}

	if (!inside)
		return;

	switch (slot->type) {
		case kSlotDocked:
		{
			LPItem* item = fItems.ItemAt(slot->index);
			LPRunningApp* app = _RunningFor(item);
			if (app != NULL && (item->IsApplication()
					|| item->IsLauncherScript()))
				_ToggleDrawer(index);
			else {
				_StartLaunchFeedback(item->Signature(), item->Path());
				_LaunchAsync(item);
			}
			break;
		}
		case kSlotRunning:
			_ToggleDrawer(index);
			break;
		case kSlotPageLeft:
		case kSlotPageRight:
			CloseDrawer();
			fPage += slot->type == kSlotPageLeft ? -1 : 1;
			_Changed(false);
			break;
		case kSlotShredder:
		{
			LPItem shredder(kLPShredder);
			PerformAction(&shredder);
			break;
		}
	}
}


bool
TLaunchPadView::ContainsScreenPoint(BPoint screenWhere)
{
	if (Window()->Frame().Contains(screenWhere))
		return true;

	if (fDrawer != NULL && fDrawer->Lock()) {
		bool inside = fDrawer->Frame().Contains(screenWhere);
		fDrawer->Unlock();
		return inside;
	}
	return false;
}


void
TLaunchPadView::MessageReceived(BMessage* message)
{
	if (message->WasDropped()) {
		_HandleDrop(message, ConvertFromScreen(message->DropPoint()));
		return;
	}

	switch (message->what) {
		case B_SOME_APP_LAUNCHED:
		{
			// Deskbar's team list hands out copies; this view only uses
			// the list itself, see _RefreshTeams()
			BList* teams = NULL;
			if (message->FindPointer("teams", (void**)&teams) == B_OK)
				delete teams;
			BBitmap* icon = NULL;
			if (message->FindPointer("icon", (void**)&icon) == B_OK)
				delete icon;
			_RefreshTeams();
			break;
		}

		case B_SOME_APP_QUIT:
		case kAddTeam:
		case kRemoveTeam:
			_RefreshTeams();
			break;

		case kMsgLaunchPadAction:
		{
			LPItem* item = fItems.ItemAt(message->GetInt32("index", -1));
			if (item == NULL)
				break;
			LPRunningApp* app = _RunningFor(item);
			if (app != NULL && (item->IsApplication()
					|| item->IsLauncherScript()))
				_ActivateApp(app);
			else {
				_StartLaunchFeedback(item->Signature(), item->Path());
				_LaunchAsync(item);
			}
			break;
		}

		case kMsgLaunchPadRemove:
			_Remove(message->GetInt32("index", -1));
			break;

		case kMsgLaunchPadKeep:
		case kMsgLaunchPadQuitApp:
		{
			const char* signature = message->GetString("signature", "");
			LPRunningApp* app = NULL;
			for (int32 i = 0; i < fRunning.CountItems(); i++) {
				if (fRunning.ItemAt(i)->signature.ICompare(signature) == 0)
					app = fRunning.ItemAt(i);
			}
			if (app == NULL)
				break;
			if (message->what == kMsgLaunchPadKeep) {
				_Keep(app, fItems.CountItems());
				break;
			}
			for (int32 i = 0; i < app->teams.CountItems(); i++) {
				BMessenger messenger(NULL,
					(team_id)(addr_t)app->teams.ItemAt(i));
				messenger.SendMessage(B_QUIT_REQUESTED);
			}
			break;
		}

		case kMsgLaunchPadShowAll:
		{
			LPRunningApp* app = NULL;
			for (int32 i = 0; i < fRunning.CountItems(); i++) {
				if (fRunning.ItemAt(i)->signature.ICompare(fDrawerSignature)
						== 0)
					app = fRunning.ItemAt(i);
			}
			CloseDrawer();
			_ActivateApp(app);
			break;
		}

		case kMsgLaunchPadWindow:
			// also restores a minimized window
			do_window_action(message->GetInt32("token", -1), B_BRING_TO_FRONT,
				BRect(), false);
			CloseDrawer();
			break;

		case kMsgLaunchPadReset:
			CloseDrawer();
			fItems.MakeEmpty();
			_AddDefaultItems();
			_Changed();
			break;

		case kMsgLaunchPadDrawerClosed:
			CloseDrawer();
			break;

		case kMsgLaunchPadPulse:
			_Pulse();
			break;

		case kMsgLaunchPadDrawerSlide:
			_SlideDrawer();
			break;

		case kMsgLaunchPadAnimate:
		{
			if (fAnimationStep < 0)
				break;
			fAnimationStep++;
			if (fAnimatingOut) {
				// pop-out: drop a little, then go behind and back home
				float t = std::min(1.0f,
					(float)fAnimationStep / kPopOutSteps);
				float y = roundf(fRestingPosition.y + kPopOutDrop * t * t);
				Window()->MoveTo(fRestingPosition.x, y);
				if (fAnimationStep >= kPopOutSteps) {
					delete fAnimation;
					fAnimation = NULL;
					fAnimationStep = -1;
					fAnimatingOut = false;
					Window()->SetFeel(B_NORMAL_WINDOW_FEEL);
					Window()->SendBehind(NULL);
					Window()->MoveTo(fRestingPosition);
				}
				break;
			}
			BRect screen(BScreen(Window()).Frame());
			float t = std::min(1.0f, (float)fAnimationStep / kAnimationSteps);
			float eased = 1 - (1 - t) * (1 - t) * (1 - t);
			float startY = screen.bottom + 1;
			float y = roundf(startY + (fRestingPosition.y - startY) * eased);
			Window()->MoveTo(fRestingPosition.x, y);
			if (fAnimationStep >= kAnimationSteps) {
				delete fAnimation;
				fAnimation = NULL;
				fAnimationStep = -1;
				Window()->MoveTo(fRestingPosition);
			}
			break;
		}

		default:
			BView::MessageReceived(message);
			break;
	}
}


void
TLaunchPadView::_HandleDrop(BMessage* message, BPoint where)
{
	_SetDropIndex(-1);
	_SetHover(-1, -1);

	bool isItem = message->what == kMsgLaunchPadDragItem;
	if (!isItem && !message->HasRef("refs"))
		return;

	int32 type = message->GetInt32("type", -1);
	int32 fromIndex = message->GetInt32("index", -1);

	int32 dockIndex = -1;
	int32 index = _DropTarget(where, message, &dockIndex);
	Slot* slot = fSlots.ItemAt(index);

	if (slot != NULL && slot->type == kSlotShredder) {
		if (isItem) {
			if (type == kSlotDocked)
				_Remove(fromIndex);
		} else {
			BObjectList<entry_ref, true>* refs
				= new BObjectList<entry_ref, true>;
			entry_ref ref;
			for (int32 i = 0; message->FindRef("refs", i, &ref) == B_OK; i++)
				refs->AddItem(new entry_ref(ref));
			BPrivate::FSMoveToTrash(refs, NULL, true);
			_UpdateShredder();
		}
		return;
	}

	// files dropped on an object: open them with it
	if (slot != NULL && !isItem) {
		if (slot->type == kSlotDocked)
			PerformAction(fItems.ItemAt(slot->index), message);
		else if (slot->type == kSlotRunning) {
			LPRunningApp* app = (LPRunningApp*)fUndocked.ItemAt(slot->index);
			be_roster->Launch(app->signature.String(), message);
		}
		return;
	}

	if (dockIndex < 0)
		return;
	if (!isItem) {
		_AddRefs(message, dockIndex);
		return;
	}

	if (type == kSlotDocked)
		_MoveDocked(fromIndex, dockIndex);
	else if (type == kSlotRunning) {
		const char* signature = message->GetString("signature", "");
		for (int32 i = 0; i < fRunning.CountItems(); i++) {
			if (fRunning.ItemAt(i)->signature.ICompare(signature) == 0) {
				_Keep(fRunning.ItemAt(i), dockIndex);
				break;
			}
		}
	}
}


void
TLaunchPadView::_AddRefs(const BMessage* message, int32 index)
{
	entry_ref ref;
	for (int32 i = 0; message->FindRef("refs", i, &ref) == B_OK; i++) {
		BPath path(&ref);
		if (path.InitCheck() != B_OK)
			continue;
		fItems.AddItem(new LPItem(kLPFile, path.Path()),
			std::min(index++, fItems.CountItems()));
	}
	_Changed();
}


void
TLaunchPadView::_MoveDocked(int32 from, int32 to)
{
	LPItem* item = fItems.ItemAt(from);
	if (item == NULL)
		return;
	fItems.RemoveItemAt(from);
	if (from < to)
		to--;
	fItems.AddItem(item, std::max((int32)0, std::min(to, fItems.CountItems())));
	_Changed();
}


void
TLaunchPadView::_Remove(int32 index)
{
	LPItem* item = fItems.ItemAt(index);
	if (item == NULL)
		return;
	CloseDrawer();
	fItems.RemoveItemAt(index);
	delete item;
	_Changed();
}


void
TLaunchPadView::_Keep(LPRunningApp* app, int32 index)
{
	if (app == NULL || app->path.Length() == 0 || _DockedForApp(app) != NULL)
		return;
	LPItem* item = new LPItem(kLPFile, app->path.String());
	item->SetSignature(app->signature.String());
	fItems.AddItem(item, std::max((int32)0,
		std::min(index, fItems.CountItems())));
	_Changed();
}


void
TLaunchPadView::_ActivateApp(LPRunningApp* app)
{
	if (app == NULL)
		return;

	LPWindowList windows;
	GetAppWindows(app, windows);
	if (windows.CountItems() == 0) {
		// no windows at all: like the Dock, ask the app for a new one
		_StartLaunchFeedback(app->signature);
		// by its file if known: a runtime signature (Qt ports) may not be
		// in the MIME database
		LPItem launch(kLPFile, app->path.String());
		launch.SetSignature(app->signature.String());
		_LaunchAsync(&launch, app->path.Length() == 0);
		return;
	}

	// Bring all of the app's shown windows forward (do_bring_to_front_team()
	// only unminimizes); if all are minimized, restore them.
	bool anyShown = false;
	for (int32 i = 0; i < windows.CountItems(); i++)
		anyShown |= !windows.ItemAt(i)->minimized;
	for (int32 i = windows.CountItems() - 1; i >= 0; i--) {
		LPWindowEntry* entry = windows.ItemAt(i);
		if (anyShown && entry->minimized)
			continue;
		do_window_action(entry->token, B_BRING_TO_FRONT, BRect(), false);
	}
}


void
TLaunchPadView::_RefreshTeams()
{
	BList infos;
	TBarApp::Subscribe(BMessenger(this), &infos);

	LPRunningList* running = new LPRunningList;
	for (int32 i = 0; i < infos.CountItems(); i++) {
		BarTeamInfo* info = (BarTeamInfo*)infos.ItemAt(i);
		LPRunningApp* app = new LPRunningApp;
		app->teams = *info->teams;
		app->signature = info->sig;
		app->name = info->name;

		// keep the icons we already have for this app
		for (int32 j = 0; j < fRunning.CountItems(); j++) {
			LPRunningApp* old = fRunning.ItemAt(j);
			if (old->signature.ICompare(app->signature) == 0) {
				app->path = old->path;
				std::swap(app->icon[0], old->icon[0]);
				std::swap(app->icon[1], old->icon[1]);
				break;
			}
		}
		if (app->path.Length() == 0 && app->teams.CountItems() > 0) {
			app_info appInfo;
			if (be_roster->GetRunningAppInfo(
					(team_id)(addr_t)app->teams.ItemAt(0), &appInfo) == B_OK) {
				BPath path(&appInfo.ref);
				app->path = path.Path();
			}
		}
		if (app->path.Length() > 0) {
			BEntry entry(app->path.String(), true);
			app->hasNode = entry.GetNodeRef(&app->node) == B_OK;
			BPath resolved;
			if (entry.GetPath(&resolved) == B_OK)
				app->resolvedPath = resolved.Path();
		}
		running->AddItem(app);
		delete info;
	}

	// a docked program that was not there before (a package activated
	// after Deskbar started) gets its signature and node looked up again
	for (int32 i = 0; i < fItems.CountItems(); i++)
		fItems.ItemAt(i)->Recheck();

	fRunning.MakeEmpty();
	for (int32 i = 0; i < running->CountItems(); i++)
		fRunning.AddItem(running->ItemAt(i));
	running->MakeEmpty(false);
	delete running;

	_Changed(false);
}


void
TLaunchPadView::_Changed(bool save)
{
	if (save)
		SaveItems();
	if (Window() == NULL)
		return;
	fBarView->UpdatePlacement();
	Invalidate();
	_UpdateDrawer();
}


void
TLaunchPadView::_OpenDrawer(int32 index)
{
	LPRunningApp* app = _AppForSlot(index);
	if (app == NULL)
		return;

	fDrawerSignature = app->signature;
	if (fDrawer == NULL) {
		fDrawer = new TDrawerWindow(BMessenger(this));
		_UpdateDrawer();
		_StartDrawerSlide();
	} else
		_UpdateDrawer();

	Invalidate();
}


void
TLaunchPadView::_UpdateDrawer()
{
	if (fDrawer == NULL || fDrawerSlideStep >= 0)
		return;

	int32 index = -1;
	LPRunningApp* app = NULL;
	for (int32 i = 0; i < fSlots.CountItems(); i++) {
		LPRunningApp* slotApp = _AppForSlot(i);
		if (slotApp != NULL
			&& slotApp->signature.ICompare(fDrawerSignature) == 0) {
			index = i;
			app = slotApp;
			break;
		}
	}
	if (app == NULL) {
		CloseDrawer();
		return;
	}

	LPWindowList* entries = new LPWindowList;
	GetAppWindows(app, *entries);

	BRect button(ConvertToScreen(_ButtonFrame(index)));
	BRect screen(BScreen(Window()).Frame());

	if (!fDrawer->Lock()) {
		delete entries;
		return;
	}

	fDrawer->View()->SetEntries(entries, app->Icon(16));
	BRect frame(fDrawer->Frame());

	// the drawer opens upwards from its tab, centred on the object
	BPoint location;
	location.x = floorf(button.left + (button.Width() - frame.Width()) / 2);
	location.y = Window()->Frame().top - 1 - frame.Height();
	if (location.y < screen.top)
		location.y = Window()->Frame().bottom + 2;
	location.x = std::max(screen.left,
		std::min(location.x, screen.right - frame.Width()));
	location.y = std::max(screen.top,
		std::min(location.y, screen.bottom - frame.Height()));
	if (location != frame.LeftTop())
		fDrawer->MoveTo(location);
	fDrawer->Unlock();
}


void
TLaunchPadView::CloseDrawer()
{
	if (fDrawer == NULL)
		return;

	delete fDrawerSlide;
	fDrawerSlide = NULL;
	fDrawerSlideStep = -1;
	if (fDrawer->Lock())
		fDrawer->Quit();
	fDrawer = NULL;
	fDrawerSignature = "";
	if (Window() != NULL)
		Invalidate();
}


struct LPLaunchJob {
	LPItem*	item;
	bool	bySignature;
};


static status_t
LaunchJobThread(void* data)
{
	LPLaunchJob* job = (LPLaunchJob*)data;
	if (job->bySignature)
		be_roster->Launch(job->item->Signature().String());
	else
		TLaunchPadView::PerformAction(job->item);
	delete job->item;
	delete job;
	return B_OK;
}


/*!	Launching waits until the app has registered, which can take a while;
	do it off the window thread so the pad keeps drawing (the launch hop).
*/
void
TLaunchPadView::_LaunchAsync(LPItem* item, bool bySignature)
{
	LPLaunchJob* job = new LPLaunchJob;
	job->item = item->Clone(false);
	job->bySignature = bySignature;
	if (bySignature)
		job->item->SetSignature(item->Signature().String());
	thread_id thread = spawn_thread(LaunchJobThread, "LaunchPad launch",
		B_NORMAL_PRIORITY, job);
	if (thread < 0 || resume_thread(thread) != B_OK) {
		LaunchJobThread(job);
	}
}


void
TLaunchPadView::_StartDrawerSlide()
{
	if (fDrawer == NULL || !fDrawer->Lock())
		return;

	fDrawerFinal = fDrawer->Frame();
	fDrawer->ResizeTo(fDrawerFinal.Width(), 0);
	fDrawer->MoveTo(fDrawerFinal.left, fDrawerFinal.bottom);
	fDrawer->View()->MoveTo(0, -fDrawerFinal.Height());
	fDrawer->Show();
	fDrawer->Unlock();

	fDrawerSlideStep = 0;
	delete fDrawerSlide;
	BMessage step(kMsgLaunchPadDrawerSlide);
	fDrawerSlide = new BMessageRunner(BMessenger(this), &step,
		kDrawerSlideInterval, kDrawerSlideSteps);
}


void
TLaunchPadView::_SlideDrawer()
{
	if (fDrawer == NULL || fDrawerSlideStep < 0)
		return;

	fDrawerSlideStep++;
	float t = std::min(1.0f, (float)fDrawerSlideStep / kDrawerSlideSteps);
	float eased = 1 - (1 - t) * (1 - t);
	float full = fDrawerFinal.Height();
	float height = roundf(full * eased);
	bool done = fDrawerSlideStep >= kDrawerSlideSteps;

	if (fDrawer->Lock()) {
		// it rises out of its tab: the bottom edge stays put
		fDrawer->MoveTo(fDrawerFinal.left, fDrawerFinal.bottom - height);
		fDrawer->ResizeTo(fDrawerFinal.Width(), height);
		fDrawer->View()->MoveTo(0, height - full);
		fDrawer->Unlock();
	}

	if (done) {
		delete fDrawerSlide;
		fDrawerSlide = NULL;
		fDrawerSlideStep = -1;
		_UpdateDrawer();
	}
}


/*!	What a drop at \a where means: the slot index of the object it opens
	with (or the Shredder), or -1 with \a _dockIndex set to where it would
	be docked. Only the gaps between objects (and the open apps' area)
	dock; the objects themselves open what is dropped on them. Objects
	dragged from the pad itself always dock.
*/
int32
TLaunchPadView::_DropTarget(BPoint where, const BMessage* message,
	int32* _dockIndex) const
{
	*_dockIndex = -1;
	bool isItem = message->what == kMsgLaunchPadDragItem;

	int32 slotIndex = _SlotAt(where);
	Slot* slot = fSlots.ItemAt(slotIndex);
	if (slot != NULL && slot->type == kSlotShredder)
		return slotIndex;
	if (slot != NULL && (slot->type == kSlotPageLeft
			|| slot->type == kSlotPageRight)) {
		return -1;
	}

	// near a boundary between docked objects: dock there
	const float zone = 10;
	int32 count = fItems.CountItems();
	for (int32 i = 0; i <= count; i++) {
		float x = _DockBoundary(i);
		if (fabs(where.x - x) <= zone) {
			*_dockIndex = i;
			return -1;
		}
	}

	if (slot != NULL && !isItem
		&& (slot->type == kSlotDocked || slot->type == kSlotRunning)) {
		return slotIndex;
	}

	if (isItem) {
		*_dockIndex = _DockIndexAt(where);
		return -1;
	}

	// anywhere else on the pad (past the docked objects): dock at the end
	*_dockIndex = count;
	return -1;
}


float
TLaunchPadView::_DockBoundary(int32 index) const
{
	// x in the middle of the gap before docked object \a index
	BRect first, last;
	int32 seen = 0;
	float before = -1, after = -1;
	for (int32 i = 0; i < fSlots.CountItems(); i++) {
		Slot* slot = fSlots.ItemAt(i);
		if (slot->type != kSlotDocked)
			continue;
		if (slot->index == index - 1)
			before = slot->frame.right;
		if (slot->index == index)
			after = slot->frame.left;
		seen++;
	}
	if (before >= 0 && after >= 0)
		return floorf((before + after) / 2);
	if (after >= 0)
		return after - floorf(fMetrics.gap / 2) - 1;
	if (before >= 0)
		return before + floorf(fMetrics.gap / 2) + 1;
	return 2;
}


BRect
TLaunchPadView::_DropMarkerFrame(int32 index) const
{
	float x = _DockBoundary(index);
	return BRect(x - 4, fMetrics.tabHeight - 2, x + 4,
		fMetrics.tabHeight + fMetrics.buttonHeight + 1);
}


void
TLaunchPadView::_SetDropIndex(int32 index)
{
	if (index == fDropIndex)
		return;
	if (fDropIndex >= 0)
		Invalidate(_DropMarkerFrame(fDropIndex).InsetByCopy(-4, 0));
	fDropIndex = index;
	if (fDropIndex >= 0)
		Invalidate(_DropMarkerFrame(fDropIndex).InsetByCopy(-4, 0));
}


void
TLaunchPadView::_ToggleDrawer(int32 index)
{
	LPRunningApp* app = _AppForSlot(index);
	if (app == NULL)
		return;
	if (fDrawer != NULL && fDrawerSignature.ICompare(app->signature) == 0) {
		CloseDrawer();
		return;
	}

	// an app without windows has nothing to list: ask it for one instead
	LPWindowList windows;
	GetAppWindows(app, windows);
	if (windows.CountItems() == 0) {
		CloseDrawer();
		_ActivateApp(app);
		return;
	}

	if (fDrawer != NULL)
		CloseDrawer();
	_OpenDrawer(index);
}


void
TLaunchPadView::_SetHover(int32 slot, int32 tab)
{
	if (slot == fHover && tab == fHoverTab)
		return;

	if (fHover >= 0 && fHover < fSlots.CountItems())
		Invalidate(fSlots.ItemAt(fHover)->frame);
	if (fHoverTab >= 0 && fHoverTab < fSlots.CountItems())
		Invalidate(fSlots.ItemAt(fHoverTab)->frame);
	fHover = slot;
	fHoverTab = tab;
	if (fHover >= 0)
		Invalidate(fSlots.ItemAt(fHover)->frame);
	if (fHoverTab >= 0)
		Invalidate(fSlots.ItemAt(fHoverTab)->frame);
}


int32
TLaunchPadView::_CountWindowsOf(const char* signature) const
{
	// a docked program being launched: whatever runs for its spot
	if (fLaunchPath.Length() > 0) {
		for (int32 i = 0; i < fItems.CountItems(); i++) {
			LPItem* item = fItems.ItemAt(i);
			if (fLaunchPath != item->Path())
				continue;
			LPRunningApp* app = _RunningFor(item);
			if (app == NULL)
				return 0;
			LPWindowList windows;
			GetAppWindows(app, windows);
			return windows.CountItems();
		}
	}
	for (int32 i = 0; i < fRunning.CountItems(); i++) {
		LPRunningApp* app = fRunning.ItemAt(i);
		if (strlen(signature) > 0 && app->signature.ICompare(signature) == 0) {
			LPWindowList windows;
			GetAppWindows(app, windows);
			return windows.CountItems();
		}
	}
	return 0;
}


void
TLaunchPadView::_StartLaunchFeedback(const BString& signature,
	const char* path)
{
	if (signature.Length() == 0 && (path == NULL || path[0] == '\0'))
		return;

	fLaunching = signature;
	fLaunchPath = path != NULL ? path : "";
	fLaunchStart = system_time();
	fLaunchWindows = _CountWindowsOf(signature.String());
	Invalidate();
}


void
TLaunchPadView::_UpdateLaunchFeedback()
{
	if (fLaunchStart <= 0)
		return;

	// hop until the app's first window shows: at least one hop, at most
	// a few seconds; an app that only raised a window it had stops sooner
	bigtime_t elapsed = system_time() - fLaunchStart;
	bool stop = elapsed > kLaunchTimeout;
	if (!stop && elapsed >= kLaunchHop) {
		int32 windows = _CountWindowsOf(fLaunching.String());
		stop = windows > fLaunchWindows
			|| (windows > 0 && elapsed > 3 * kLaunchHop);
	}
	if (stop) {
		fLaunchStart = 0;
		fLaunching = "";
		fLaunchPath = "";
	}

	for (int32 i = 0; i < fSlots.CountItems(); i++) {
		Slot* slot = fSlots.ItemAt(i);
		if (slot->type == kSlotDocked || slot->type == kSlotRunning)
			Invalidate(_ButtonFrame(i));
	}
}


//	#pragma mark - pop-up from the screen edge


void
TLaunchPadView::SetRestingPosition(BPoint topLeft)
{
	fRestingPosition = topLeft;
}


/*!	Is any other visible window in front of the pad and overlapping it?
*/
bool
TLaunchPadView::_IsCovered(bool anyOrder)
{
	int32* tokens = NULL;
	int32 count = 0;
	if (BPrivate::get_window_order(-1, &tokens, &count) != B_OK
		|| tokens == NULL) {
		return false;
	}

	static team_id sTeam = -1;
	if (sTeam < 0) {
		app_info info;
		be_app->GetAppInfo(&info);
		sTeam = info.team;
	}

	BRect frame(Window()->Frame());
	bool covered = false;
	for (int32 i = 0; i < count && !covered; i++) {
		client_window_info* info = get_window_info(tokens[i]);
		if (info == NULL)
			continue;
		BRect window(info->window_left, info->window_top, info->window_right,
			info->window_bottom);
		if (info->team == sTeam) {
			// everything after the pad itself is behind it; Deskbar's own
			// menus and the drawer do not count
			if (!anyOrder && window.LeftTop() == frame.LeftTop()
				&& fabs(window.Width() - frame.Width()) < 1) {
				free(info);
				break;
			}
		} else if (info->show_hide_level <= 0 && !info->is_mini
			&& info->feel != kDesktopWindowFeel
			&& window.InsetByCopy(-info->border_size, -info->border_size)
				.Intersects(frame)) {
			covered = true;
		}
		free(info);
	}
	free(tokens);
	return covered;
}


void
TLaunchPadView::_PopUp()
{
	fRaised = true;
	fAnimatingOut = false;
	Window()->SetFeel(B_FLOATING_ALL_WINDOW_FEEL);

	// Haiku and Beacon have no "reduce motion" setting yet; if one is
	// added, skip the slide here and just show the pad.
	delete fAnimation;
	BRect screen(BScreen(Window()).Frame());
	Window()->MoveTo(fRestingPosition.x, screen.bottom + 1);
	fAnimationStep = 0;
	BMessage step(kMsgLaunchPadAnimate);
	fAnimation = new BMessageRunner(BMessenger(this), &step,
		kAnimationInterval, kAnimationSteps);
}


void
TLaunchPadView::_Lower()
{
	// An ordinary window again, behind the others. (Only changing the feel
	// is not enough: a click into the window that already has the focus
	// does not bring that window to the front.)
	fRaised = false;
	if (_IsCovered(true)) {
		// pop-out, the mirror of the pop-in: the pad drops ~14 px and
		// then goes behind the windows that cover it (Haiku windows have
		// no opacity, so there is no fade)
		delete fAnimation;
		fAnimatingOut = true;
		fAnimationStep = 0;
		BMessage step(kMsgLaunchPadAnimate);
		fAnimation = new BMessageRunner(BMessenger(this), &step,
			kAnimationInterval, kPopOutSteps);
		return;
	}
	Window()->SetFeel(B_NORMAL_WINDOW_FEEL);
	Window()->SendBehind(NULL);
}


/*!	Is  screenWhere in one of Deskbar's other windows (a menu, the
	Window List, an alert)?
*/
bool
TLaunchPadView::_InOwnWindow(BPoint screenWhere)
{
	// asks the app_server, since BApplication::WindowAt() leaves out
	// menu windows
	static team_id sTeam = -1;
	if (sTeam < 0) {
		app_info info;
		be_app->GetAppInfo(&info);
		sTeam = info.team;
	}

	int32 count = 0;
	int32* tokens = get_token_list(sTeam, &count);
	if (tokens == NULL)
		return false;

	BRect pad(Window()->Frame());
	bool inside = false;
	for (int32 i = 0; i < count && !inside; i++) {
		client_window_info* info = get_window_info(tokens[i]);
		if (info == NULL)
			continue;
		BRect frame(info->window_left, info->window_top, info->window_right,
			info->window_bottom);
		if (info->show_hide_level <= 0 && frame != pad
			&& frame.Contains(screenWhere)) {
			inside = true;
		}
		free(info);
	}
	free(tokens);
	return inside;
}


void
TLaunchPadView::_Pulse()
{
	if (IsHidden() || !fBarView->LaunchPad())
		return;

	fPulseCount++;
	_UpdateLaunchFeedback();

	// The Beacon button was seen half drawn or without its label on the
	// Orange Pi RV, right after boot (not reproduced in the VM). Repaint
	// it now and then: every second for the first half minute, then every
	// ten seconds. It is a small bar, so this costs next to nothing.
	bigtime_t now = system_time();
	bigtime_t sinceStart = now - fAttachTime;
	bigtime_t every = sinceStart < 30000000 ? 1000000 : 10000000;
	if (now - fMenuRepaint >= every) {
		fMenuRepaint = now;
		BView* menuBar = (BView*)fBarView->BarMenuBar();
		if (menuBar != NULL && menuBar->Window() == Window())
			menuBar->Invalidate();
	}

	BPoint where;
	uint32 buttons;
	get_mouse(&where, &buttons);
	BRect screen(BScreen(Window()).Frame());
	BRect frame(Window()->Frame());

	if (!fRaised) {
		// the mouse touches the bottom screen edge below the pad (also
		// while dragging, so that files can be dropped on a covered pad)
		if (where.y >= screen.bottom - 1 && where.x >= frame.left
			&& where.x <= frame.right && _IsCovered()) {
			_PopUp();
		}
	}
	if (fDrawer != NULL && buttons != 0 && fLastButtons == 0
		&& !ContainsScreenPoint(where)) {
		// a click anywhere else closes the window list
		CloseDrawer();
	}
	if (fRaised && fAnimationStep < 0) {
		// back behind the other windows once the mouse has left the pad
		// and a click goes somewhere else (not into Deskbar's own menus)
		bool pressed = buttons != 0 && fLastButtons == 0;
		if (pressed && !ContainsScreenPoint(where)
			&& !_InOwnWindow(where)) {
			_Lower();
		}
	}
	fLastButtons = buttons;

	if (fPulseCount % 20 == 0) {
		// once a second: the window drawer; every 3 s: the Shredder
		if (fDrawer != NULL) {
			if (!fRaised && _IsCovered())
				CloseDrawer();
			else
				_UpdateDrawer();
		}
		if (fPulseCount % 60 == 0) {
			bool wasFull = fShredderFull;
			_UpdateShredder();
			if (wasFull != fShredderFull)
				Invalidate();
		}
	}
}


void
TLaunchPadView::_UpdateShredder()
{
	BPath path;
	fShredderFull = false;
	if (find_directory(B_TRASH_DIRECTORY, &path) == B_OK) {
		BDirectory trash(path.Path());
		fShredderFull = trash.InitCheck() == B_OK
			&& trash.CountEntries() > 0;
	}
}


void
TLaunchPadView::_ShowContextMenu(BPoint where, int32 index)
{
	desk_settings* settings = static_cast<TBarApp*>(be_app)->Settings();
	BPopUpMenu* menu = new BPopUpMenu("LaunchPad", false, false);
	BMenuItem* item;

	Slot* slot = fSlots.ItemAt(index);
	LPRunningApp* app = _AppForSlot(index);
	if (slot != NULL && slot->type == kSlotDocked) {
		BMessage* open = new BMessage(kMsgLaunchPadAction);
		open->AddInt32("index", slot->index);
		item = new BMenuItem(B_TRANSLATE("Open"), open);
		item->SetTarget(this);
		menu->AddItem(item);

		BMessage* remove = new BMessage(kMsgLaunchPadRemove);
		remove->AddInt32("index", slot->index);
		item = new BMenuItem(B_TRANSLATE("Remove from LaunchPad"), remove);
		item->SetTarget(this);
		menu->AddItem(item);
	} else if (slot != NULL && slot->type == kSlotRunning) {
		BMessage* keep = new BMessage(kMsgLaunchPadKeep);
		keep->AddString("signature", app->signature);
		item = new BMenuItem(B_TRANSLATE("Keep in LaunchPad"), keep);
		item->SetTarget(this);
		item->SetEnabled(app->path.Length() > 0);
		menu->AddItem(item);
	}
	if (app != NULL) {
		BMessage* quit = new BMessage(kMsgLaunchPadQuitApp);
		quit->AddString("signature", app->signature);
		item = new BMenuItem(B_TRANSLATE("Quit"), quit);
		item->SetTarget(this);
		menu->AddItem(item);
	}
	if (menu->CountItems() > 0)
		menu->AddSeparatorItem();

	// "Horizontal/Vertical" and "Float on top" are not offered yet: the pad
	// is fixed at the bottom centre
	struct {
		const char*	label;
		const char*	name;
		bool		value;
		bool		marked;
	} toggles[] = {
		{ B_TRANSLATE("Small icons"), "lpSmallIcons", !settings->lpSmallIcons,
			settings->lpSmallIcons },
		{ B_TRANSLATE("Show text"), "lpLabels", !settings->lpLabels,
			settings->lpLabels },
	};
	for (size_t i = 0; i < sizeof(toggles) / sizeof(toggles[0]); i++) {
		BMessage* message = new BMessage(kMsgLaunchPadSetting);
		message->AddString("name", toggles[i].name);
		message->AddBool("value", toggles[i].value);
		item = new BMenuItem(toggles[i].label, message);
		item->SetMarked(toggles[i].marked);
		item->SetTarget(be_app);
		menu->AddItem(item);
	}

	menu->AddSeparatorItem();
	item = new BMenuItem(B_TRANSLATE("Restore default objects"),
		new BMessage(kMsgLaunchPadReset));
	item->SetTarget(this);
	menu->AddItem(item);

	BMessage* classic = new BMessage(kMsgLaunchPadSetting);
	classic->AddString("name", "launchPad");
	classic->AddBool("value", false);
	item = new BMenuItem(B_TRANSLATE("Use classic Deskbar"), classic);
	item->SetTarget(be_app);
	menu->AddItem(item);

	item = new BMenuItem(B_TRANSLATE("Deskbar preferences" B_UTF8_ELLIPSIS),
		new BMessage(kConfigShow));
	item->SetTarget(be_app);
	menu->AddItem(item);

	menu->SetAsyncAutoDestruct(true);
	menu->Go(ConvertToScreen(where), true, true, true);
}


//	#pragma mark - actions


void
TLaunchPadView::PerformAction(LPItem* item, const BMessage* refs)
{
	if (item == NULL)
		return;

	switch (item->Kind()) {
		case kLPLockup:
			// Lockup = start the screen blanker now; it asks for the
			// password set in ScreenSaver preferences, if any
			be_roster->Launch(kScreenBlankerSignature);
			return;

		case kLPFind:
		{
			BMessenger tracker(kTrackerSignature);
			tracker.SendMessage(kFindButton);
			return;
		}

		case kLPShredder:
		{
			// clicking the Shredder opens the Trash
			BPath path;
			entry_ref ref;
			if (find_directory(B_TRASH_DIRECTORY, &path) == B_OK
				&& get_ref_for_path(path.Path(), &ref) == B_OK) {
				be_roster->Launch(&ref);
			}
			return;
		}

		case kLPWindowList:
			be_app->PostMessage(kMsgShowWindowList);
			return;

		case kLPShutdown:
			// from the application thread, so the alert is centred on the
			// screen and not on the LaunchPad
			be_app->PostMessage(kMsgShowShutdownAlert);
			return;
	}

	BEntry entry(item->Path(), true);
	entry_ref ref;
	if (entry.GetRef(&ref) != B_OK || !entry.Exists()) {
		BString text(B_TRANSLATE("The object \"%name%\" could not be found. "
			"It may have been moved or deleted."));
		text.ReplaceFirst("%name%", item->Label());
		BAlert* alert = new BAlert(B_TRANSLATE("LaunchPad"), text.String(),
			B_TRANSLATE("OK"), NULL, NULL, B_WIDTH_AS_USUAL, B_WARNING_ALERT);
		alert->SetFlags(alert->Flags() | B_CLOSE_ON_ESCAPE);
		alert->Go(NULL);
		return;
	}

	if (refs == NULL && item->IsLauncherScript()) {
		// a launcher script is run, not opened (the roster may hand a
		// typed script to its text editor)
		BPath script(&ref);
		const char* args[] = { script.Path(), NULL };
		thread_id thread = load_image(1, args, (const char**)environ);
		if (thread >= 0) {
			resume_thread(thread);
			return;
		}
	}

	team_id team = -1;
	status_t status = be_roster->Launch(&ref, refs, &team);
	if (status == B_ALREADY_RUNNING && team >= 0)
		be_roster->ActivateApp(team);
}


void
TLaunchPadView::ShowShutdownAlert()
{
	// Warp-style confirmation; Restart is offered beside OK
	BAlert* alert = new BAlert(B_TRANSLATE("Shut down"),
		B_TRANSLATE("Shut down will close all open windows and end all "
			"running programs.\n\n"
			"Select OK to shut down the computer, or Restart to start it "
			"again afterwards."),
		B_TRANSLATE("Cancel"), B_TRANSLATE("Restart"), B_TRANSLATE("OK"),
		B_WIDTH_AS_USUAL, B_OFFSET_SPACING, B_WARNING_ALERT);
	alert->SetShortcut(0, B_ESCAPE);
	alert->SetFlags(alert->Flags() | B_CLOSE_ON_ESCAPE);
	// above the LaunchPad, which floats over all windows
	alert->SetFeel(B_MODAL_ALL_WINDOW_FEEL);
	alert->Go(new BInvoker(new BMessage(kMsgShutdownChoice), be_app));
}


//	#pragma mark - persistence


static status_t
LaunchPadSettingsPath(BPath& path)
{
	status_t status = GetDeskbarSettingsDirectory(path, true);
	if (status == B_OK)
		status = path.Append(kLaunchPadFile);
	return status;
}


void
TLaunchPadView::_LoadItems()
{
	BPath path;
	BFile file;
	BMessage archive;
	if (LaunchPadSettingsPath(path) == B_OK
		&& file.SetTo(path.Path(), B_READ_ONLY) == B_OK
		&& archive.Unflatten(&file) == B_OK) {
		BMessage child;
		for (int32 i = 0; archive.FindMessage("item", i, &child) == B_OK;
				i++) {
			LPItem* item = LPItem::Instantiate(&child);
			if (item != NULL)
				fItems.AddItem(item);
		}
		return;
	}

	_AddDefaultItems();
}


void
TLaunchPadView::SaveItems()
{
	BMessage archive;
	for (int32 i = 0; i < fItems.CountItems(); i++) {
		BMessage child;
		fItems.ItemAt(i)->Archive(&child);
		archive.AddMessage("item", &child);
	}

	BPath path;
	BFile file;
	if (LaunchPadSettingsPath(path) == B_OK
		&& file.SetTo(path.Path(), B_WRITE_ONLY | B_CREATE_FILE
			| B_ERASE_FILE) == B_OK) {
		archive.Flatten(&file);
	}
}


static void
AddFileItem(LPItemList& list, const char* path, const char* label = NULL,
	const char* icon = NULL)
{
	BEntry entry(path);
	if (entry.Exists())
		list.AddItem(new LPItem(kLPFile, path, label, icon));
}


void
TLaunchPadView::_AddDefaultItems()
{
	// Docked by default: Home (Tracker), Terminal, the web browser and
	// Setup. Lockup, Find, Window List and Shut down are in the Beacon menu,
	// the Shredder is always at the right end.
	LPItem* home = new LPItem(kLPFile, "/boot/home", B_TRANSLATE("Home"),
		"home");
	home->SetSignature(kTrackerSignature);
	fItems.AddItem(home);

	AddFileItem(fItems, "/boot/system/apps/Terminal", NULL, "terminal");

	BEntry netfarer("/boot/system/apps/Netfarer/Netfarer");
	if (netfarer.Exists())
		AddFileItem(fItems, "/boot/system/apps/Netfarer/Netfarer");
	else
		AddFileItem(fItems, "/boot/system/apps/WebPositive");

	// not when the folder is empty or missing (small images without
	// preferences, such as the browser demo: Tracker creates the folder
	// at start, so it raced with this)
	BDirectory preferences("/boot/system/preferences");
	if (preferences.InitCheck() == B_OK && preferences.CountEntries() > 0) {
		AddFileItem(fItems, "/boot/system/preferences",
			B_TRANSLATE("Setup"), "setup");
	}
}
