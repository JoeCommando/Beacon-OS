/*
 * Copyright 2026, Beacon contributors.
 * Distributed under the terms of the MIT License.
 *
 * Beacon: an OS/2 Warp-style Window List (Ctrl+Esc or the LaunchPad's
 * Window List object): every running program with its windows, with
 * Show (switch to), Hide and Close.
 */
#ifndef WINDOW_LIST_WINDOW_H
#define WINDOW_LIST_WINDOW_H


#include <String.h>
#include <Window.h>


class BButton;
class BMessageRunner;
class BOutlineListView;


class TWindowListWindow : public BWindow {
public:
								TWindowListWindow();
	virtual						~TWindowListWindow();

	virtual	bool				QuitRequested();
	virtual	void				MessageReceived(BMessage* message);
	virtual	void				Show();
	virtual	void				Hide();

			void				Toggle();

private:
			void				_Refresh(bool force);
			void				_DoAction(uint32 action);
			void				_UpdateButtons();
			void				_ShowContextMenu(BPoint screenWhere);

			BOutlineListView*	fList;
			BButton*			fShowButton;
			BButton*			fHideButton;
			BButton*			fCloseButton;
			BMessageRunner*		fRunner;
			BString				fSnapshot;
};


#endif	// WINDOW_LIST_WINDOW_H
