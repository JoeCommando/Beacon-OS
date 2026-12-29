/*
 * Copyright 2026, Beacon contributors.
 * Distributed under the terms of the MIT License.
 *
 * Beacon: OS/2 Warp-style Window List, see WindowListWindow.h.
 */


#include "WindowListWindow.h"

#include <stdlib.h>
#include <string.h>

#include <Bitmap.h>
#include <Button.h>
#include <Catalog.h>
#include <LayoutBuilder.h>
#include <List.h>
#include <ListItem.h>
#include <MenuItem.h>
#include <MessageFilter.h>
#include <MessageRunner.h>
#include <NodeInfo.h>
#include <OutlineListView.h>
#include <PopUpMenu.h>
#include <Roster.h>
#include <Screen.h>
#include <ScrollView.h>
#include <String.h>

#include <DeskbarPrivate.h>
#include <WindowInfo.h>
#include <WindowPrivate.h>

#include "BarApp.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "WindowList"


static const uint32 kMsgRefresh = 'WLrf';
static const uint32 kMsgShow = 'WLsh';
static const uint32 kMsgHide = 'WLhd';
static const uint32 kMsgClose = 'WLcl';
static const uint32 kMsgSelection = 'WLsl';
static const uint32 kMsgInvoke = 'WLiv';
static const uint32 kMsgContextMenu = 'WLcm';


class TWindowListItem : public BListItem {
public:
	TWindowListItem(team_id team, int32 token, const char* label,
			BBitmap* icon, bool minimized)
		:
		BListItem(token < 0 ? 0 : 1, token < 0),
		fTeam(team),
		fToken(token),
		fLabel(label),
		fIcon(icon),
		fMinimized(minimized)
	{
	}

	~TWindowListItem()
	{
		delete fIcon;
	}

	virtual void DrawItem(BView* owner, BRect frame, bool complete)
	{
		rgb_color low = IsSelected()
			? ui_color(B_LIST_SELECTED_BACKGROUND_COLOR)
			: owner->ViewColor();
		owner->SetLowColor(low);
		owner->FillRect(frame, B_SOLID_LOW);

		float x = frame.left + 2;
		if (fIcon != NULL) {
			owner->SetDrawingMode(B_OP_ALPHA);
			owner->DrawBitmap(fIcon, BPoint(x,
				frame.top + floorf((frame.Height() - 15) / 2)));
			owner->SetDrawingMode(B_OP_COPY);
			x += 20;
		}

		font_height fh;
		owner->GetFontHeight(&fh);
		rgb_color text = IsSelected()
			? ui_color(B_LIST_SELECTED_ITEM_TEXT_COLOR)
			: ui_color(B_LIST_ITEM_TEXT_COLOR);
		if (fMinimized)
			text = mix_color(text, low, 128);
		owner->SetHighColor(text);
		BString label(fLabel);
		if (fMinimized)
			label.Prepend("(").Append(")");
		owner->DrawString(label.String(), BPoint(x,
			frame.top + floorf((frame.Height() + fh.ascent - fh.descent) / 2)));
	}

	virtual void Update(BView* owner, const BFont* font)
	{
		BListItem::Update(owner, font);
		SetHeight(std::max(Height(), 18.0f));
	}

	team_id Team() const { return fTeam; }
	int32 Token() const { return fToken; }
	const char* Label() const { return fLabel.String(); }

private:
	team_id		fTeam;
	int32		fToken;
	BString		fLabel;
	BBitmap*	fIcon;
	bool		fMinimized;
};


// right-click on the list opens the Show/Hide/Close menu
class TWindowListMouseFilter : public BMessageFilter {
public:
	TWindowListMouseFilter(TWindowListWindow* window)
		:
		BMessageFilter(B_ANY_DELIVERY, B_ANY_SOURCE, B_MOUSE_DOWN),
		fWindow(window)
	{
	}

	virtual filter_result Filter(BMessage* message, BHandler** target)
	{
		BPoint where;
		if ((message->GetInt32("buttons", 0) & B_SECONDARY_MOUSE_BUTTON) != 0
			&& message->FindPoint("screen_where", &where) == B_OK) {
			BMessage menu(kMsgContextMenu);
			menu.AddPoint("where", where);
			fWindow->PostMessage(&menu);
			return B_SKIP_MESSAGE;
		}
		return B_DISPATCH_MESSAGE;
	}

private:
	TWindowListWindow* fWindow;
};


TWindowListWindow::TWindowListWindow()
	:
	BWindow(BRect(0, 0, 359, 299), B_TRANSLATE("Window List"),
		B_TITLED_WINDOW, B_NOT_ZOOMABLE | B_AUTO_UPDATE_SIZE_LIMITS
			| B_CLOSE_ON_ESCAPE, B_ALL_WORKSPACES),
	fRunner(NULL)
{
	fList = new BOutlineListView("windows");
	fList->SetSelectionMessage(new BMessage(kMsgSelection));
	fList->SetInvocationMessage(new BMessage(kMsgInvoke));
	fList->AddFilter(new TWindowListMouseFilter(this));
	BScrollView* scroller = new BScrollView("scroller", fList, 0, false, true);

	fShowButton = new BButton(B_TRANSLATE("Show"), new BMessage(kMsgShow));
	fHideButton = new BButton(B_TRANSLATE("Hide"), new BMessage(kMsgHide));
	fCloseButton = new BButton(B_TRANSLATE("Close"), new BMessage(kMsgClose));

	BLayoutBuilder::Group<>(this, B_VERTICAL, B_USE_SMALL_SPACING)
		.SetInsets(B_USE_SMALL_SPACING)
		.Add(scroller, 1.0f)
		.AddGroup(B_HORIZONTAL)
			.AddGlue()
			.Add(fShowButton)
			.Add(fHideButton)
			.Add(fCloseButton)
		.End();

	SetSizeLimits(240, B_SIZE_UNLIMITED, 160, B_SIZE_UNLIMITED);
	ResizeTo(359, 299);
	CenterOnScreen();
	_UpdateButtons();
}


TWindowListWindow::~TWindowListWindow()
{
	delete fRunner;
}


bool
TWindowListWindow::QuitRequested()
{
	// closing only hides it, Deskbar keeps the window around
	if (!IsHidden())
		Hide();
	return false;
}


void
TWindowListWindow::Show()
{
	_Refresh(true);
	if (fRunner == NULL) {
		BMessage refresh(kMsgRefresh);
		fRunner = new BMessageRunner(BMessenger(this), &refresh, 1000000);
	}
	BWindow::Show();
	fList->MakeFocus(true);
}


void
TWindowListWindow::Hide()
{
	delete fRunner;
	fRunner = NULL;
	BWindow::Hide();
}


void
TWindowListWindow::Toggle()
{
	if (IsHidden()) {
		SetWorkspaces(B_CURRENT_WORKSPACE);
		SetWorkspaces(B_ALL_WORKSPACES);
		Show();
		Activate();
	} else if (!IsActive())
		Activate();
	else
		Hide();
}


void
TWindowListWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgRefresh:
			_Refresh(false);
			break;

		case kMsgSelection:
			_UpdateButtons();
			break;

		case kMsgInvoke:
		case kMsgShow:
			_DoAction(kMsgShow);
			break;

		case kMsgHide:
		case kMsgClose:
			_DoAction(message->what);
			break;

		case kMsgContextMenu:
			_ShowContextMenu(message->GetPoint("where", B_ORIGIN));
			break;

		default:
			BWindow::MessageReceived(message);
			break;
	}
}


static bool
ShouldBeListed(client_window_info* info)
{
	// same rule as Deskbar's window menus
	return (info->feel == B_NORMAL_WINDOW_FEEL
			|| info->feel == kWindowScreenFeel)
		&& info->show_hide_level <= 0;
}


void
TWindowListWindow::_Refresh(bool force)
{
	// gather programs and their windows
	BList teams;
	be_roster->GetAppList(&teams);

	struct Entry {
		team_id	team;
		int32	token;
		BString	label;
		bool	minimized;
		entry_ref ref;
	};
	BList entries;
	BString snapshot;

	for (int32 i = 0; i < teams.CountItems(); i++) {
		team_id team = (team_id)(addr_t)teams.ItemAt(i);
		app_info info;
		if (be_roster->GetRunningAppInfo(team, &info) != B_OK)
			continue;
		if ((info.flags & B_BACKGROUND_APP) != 0)
			continue;
		if (strcasecmp(info.signature, kDeskbarSignature) == 0)
			continue;

		int32 count = 0;
		int32* tokens = get_token_list(team, &count);
		BList windows;
		for (int32 j = 0; j < count; j++) {
			client_window_info* window = get_window_info(tokens[j]);
			if (window == NULL)
				continue;
			if (ShouldBeListed(window)) {
				Entry* entry = new Entry;
				entry->team = team;
				entry->token = window->server_token;
				entry->label = window->name;
				entry->minimized = window->is_mini;
				windows.AddItem(entry);
			}
			free(window);
		}
		free(tokens);
		if (windows.IsEmpty())
			continue;

		Entry* app = new Entry;
		app->team = team;
		app->token = -1;
		app->label = info.ref.name;
		app->minimized = false;
		app->ref = info.ref;
		entries.AddItem(app);
		entries.AddList(&windows);
	}

	for (int32 i = 0; i < entries.CountItems(); i++) {
		Entry* entry = (Entry*)entries.ItemAt(i);
		snapshot << entry->team << ':' << entry->token << ':'
			<< (entry->minimized ? "m" : "") << entry->label << '\n';
	}

	if (force || snapshot != fSnapshot) {
		fSnapshot = snapshot;

		// keep the selection across the rebuild
		team_id selectedTeam = -1;
		int32 selectedToken = -1;
		TWindowListItem* selected = dynamic_cast<TWindowListItem*>(
			fList->ItemAt(fList->CurrentSelection()));
		if (selected != NULL) {
			selectedTeam = selected->Team();
			selectedToken = selected->Token();
		}

		while (fList->FullListCountItems() > 0) {
			BListItem* item = fList->FullListItemAt(0);
			fList->RemoveItem(item);
			delete item;
		}

		TWindowListItem* parent = NULL;
		for (int32 i = 0; i < entries.CountItems(); i++) {
			Entry* entry = (Entry*)entries.ItemAt(i);
			BBitmap* icon = NULL;
			if (entry->token < 0) {
				icon = new BBitmap(BRect(0, 0, 15, 15), B_RGBA32);
				if (BNodeInfo::GetTrackerIcon(&entry->ref, icon, B_MINI_ICON)
						!= B_OK) {
					delete icon;
					icon = NULL;
				}
			}
			TWindowListItem* item = new TWindowListItem(entry->team,
				entry->token, entry->label.String(), icon, entry->minimized);
			if (entry->token < 0) {
				fList->AddItem(item);
				parent = item;
			} else if (parent != NULL)
				fList->AddUnder(item, parent);
			else
				fList->AddItem(item);

			if (entry->team == selectedTeam && entry->token == selectedToken)
				fList->Select(fList->IndexOf(item));
		}
	}

	for (int32 i = 0; i < entries.CountItems(); i++)
		delete (Entry*)entries.ItemAt(i);

	_UpdateButtons();
}


void
TWindowListWindow::_UpdateButtons()
{
	bool enabled = fList->CurrentSelection() >= 0;
	fShowButton->SetEnabled(enabled);
	fHideButton->SetEnabled(enabled);
	fCloseButton->SetEnabled(enabled);
}


void
TWindowListWindow::_DoAction(uint32 action)
{
	TWindowListItem* item = dynamic_cast<TWindowListItem*>(
		fList->ItemAt(fList->CurrentSelection()));
	if (item == NULL)
		return;

	team_id team = item->Team();
	int32 token = item->Token();

	switch (action) {
		case kMsgShow:
			if (token >= 0)
				do_window_action(token, B_BRING_TO_FRONT, BRect(), false);
			else
				do_bring_to_front_team(BRect(), team, false);
			break;

		case kMsgHide:
			if (token >= 0)
				do_window_action(token, B_MINIMIZE_WINDOW, BRect(), false);
			else
				do_minimize_team(BRect(), team, false);
			break;

		case kMsgClose:
		{
			BMessenger app(NULL, team);
			if (token < 0) {
				app.SendMessage(B_QUIT_REQUESTED);
				break;
			}
			// ask the program to close this window, by its title
			BMessage quit(B_QUIT_REQUESTED);
			quit.AddSpecifier("Window", item->Label());
			app.SendMessage(&quit);
			break;
		}
	}

	_Refresh(true);
}


void
TWindowListWindow::_ShowContextMenu(BPoint screenWhere)
{
	BPoint where = fList->ConvertFromScreen(screenWhere);
	int32 index = fList->IndexOf(where);
	if (index < 0)
		return;
	fList->Select(index);

	BPopUpMenu* menu = new BPopUpMenu("window list", false, false);
	menu->AddItem(new BMenuItem(B_TRANSLATE("Show"), new BMessage(kMsgShow)));
	menu->AddItem(new BMenuItem(B_TRANSLATE("Hide"), new BMessage(kMsgHide)));
	menu->AddItem(new BMenuItem(B_TRANSLATE("Close"),
		new BMessage(kMsgClose)));
	menu->SetTargetForItems(this);
	menu->SetAsyncAutoDestruct(true);
	menu->Go(screenWhere, true, true, true);
}
