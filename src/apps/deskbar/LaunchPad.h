/*
 * Copyright 2026, Beacon contributors.
 * Distributed under the terms of the MIT License.
 *
 * Beacon: the LaunchPad, Deskbar's OS/2 Warp 3-looking, macOS Dock-like
 * mode. A row of large raised object buttons along the bottom of the
 * screen: docked objects (kept in ~/config/settings/deskbar/launchpad_dock),
 * then the running applications that are not docked (paged when they do
 * not fit), then the Shredder. A running application has a small lamp and
 * an arrow tab that opens a drawer listing its windows. Objects are docked
 * by dropping files on the pad or with "Keep in LaunchPad", and removed by
 * dragging them off. The pad is an ordinary window; when covered, it pops
 * up when the mouse touches the bottom screen edge.
 */
#ifndef LAUNCHPAD_H
#define LAUNCHPAD_H


#include <Node.h>
#include <Locker.h>
#include <Messenger.h>
#include <ObjectList.h>
#include <String.h>
#include <View.h>
#include <Window.h>


class BBitmap;
class BMessageRunner;
class BPopUpMenu;
class TBarView;
class TDrawerWindow;


// messages
const uint32 kMsgShowWindowList		= 'WLst';	// also sent on Ctrl+Esc
const uint32 kMsgLaunchPadSetting	= 'LPst';	// "name" + bool/int "value"
const uint32 kMsgLaunchPadReset		= 'LPrs';
const uint32 kMsgLaunchPadAction	= 'LPac';	// "parent", "index"
const uint32 kMsgLaunchPadDrop		= 'LPdd';	// "parent", "index", refs
const uint32 kMsgLaunchPadMove		= 'LPmv';	// "from_parent", "from_index",
												// "parent", "index"
const uint32 kMsgLaunchPadRemove	= 'LPrm';	// "parent", "index"
const uint32 kMsgLaunchPadDrawerClosed = 'LPdc';
const uint32 kMsgLaunchPadDragItem	= 'LPit';	// drag message: "parent",
												// "index"
const uint32 kMsgShutdownChoice		= 'LPsd';	// "which" from the alert
const uint32 kMsgShowShutdownAlert	= 'LPsa';
const uint32 kMsgLaunchPadDoKind	= 'LPdk';	// "kind": run a built-in
const uint32 kMsgLaunchPadPulse		= 'LPpu';	// edge watch, drawer refresh
const uint32 kMsgLaunchPadAnimate	= 'LPan';	// slide-up step
const uint32 kMsgLaunchPadKeep		= 'LPkp';	// "app": dock a running app
const uint32 kMsgLaunchPadQuitApp	= 'LPqa';	// "app"
const uint32 kMsgLaunchPadWindow	= 'LPwn';	// "team", "token": show it
const uint32 kMsgLaunchPadDrawerSlide = 'LPds';
const uint32 kMsgLaunchPadShowAll	= 'LPsw';
const uint32 kMsgLaunchPadPage		= 'LPpg';	// "delta"

// built-in icons, in the order of the Grok sheet
enum {
	kLPIconLockup = 0,
	kLPIconFind,
	kLPIconShredder,
	kLPIconWindowList,
	kLPIconShutdown,
	kLPIconPrograms,
	kLPIconProgram,
	kLPIconSetup,
	kLPIconDrawerUp,
	kLPIconDrawerDown,
	kLPIconHome,
	kLPIconHelp,
	kLPIconBeacon,
	kLPIconTerminal,
	kLPIconShredderFull,
	kLPIconRunning,
	kLPIconAppDefault,
	kLPIconPageLeft,
	kLPIconPageRight,
	kLPIconCount
};

// object kinds
enum {
	kLPFile = 0,
	kLPLockup,
	kLPFind,
	kLPShredder,
	kLPWindowList,
	kLPShutdown
};


const BBitmap*	LaunchPadIcon(int32 which, int32 size);
int32			LaunchPadIconByName(const char* name);

// Warp 3 look helpers
rgb_color		LaunchPadGrey();
// debug log to the syslog, on while BEACON_LAUNCHPAD_DEBUG is set or
// ~/config/settings/deskbar/launchpad_debug exists (checked every 2 s)
bool			LaunchPadDebug();
void			LaunchPadLog(const char* format, ...)
					__attribute__((format(printf, 1, 2)));
void			DrawWarpBevel(BView* view, BRect frame, bool raised,
					int32 width = 1);
void			DrawWarpGroove(BView* view, BRect frame);
void			DrawWarpPanel(BView* view, BRect frame, bool raised,
					int32 width, float radius, rgb_color face,
					const rgb_color* outside, bool rim = false);
void			FillWarpRoundRect(BView* view, BRect rect, float radius,
					rgb_color color);
rgb_color		LaunchPadDesktopColor(BView* view);
const BBitmap*	LaunchPadMirroredIcon(int32 which, int32 size);


class LPItem {
public:
								LPItem(int32 kind, const char* path = NULL,
									const char* label = NULL,
									const char* iconName = NULL);
								~LPItem();

	static	LPItem*				Instantiate(const BMessage* archive);
			void				Archive(BMessage* archive,
									bool withDrawer = true) const;
			LPItem*				Clone(bool withDrawer) const;

			int32				Kind() const { return fKind; }
			const char*			Path() const { return fPath.String(); }
			BString				Label() const;
			const BBitmap*		Icon(int32 size);
			bool				IsApplication() const;
			bool				Exists() const;
			BString				Signature();
			// the executable a docked application resolves to
			bool				GetExecutableNode(node_ref* node);
			// a launcher script (an executable that is not ELF, such as
			// Netfarer's), started directly rather than through the roster
			bool				IsLauncherScript() const;
			// the folder whose programs a launcher script starts ("/"
			// ended, links resolved), empty if none: see LauncherFolder()
			BString				LauncherFolder();
			// look again (an app may not have been there at load time)
			void				Recheck();
			void				SetSignature(const char* signature)
									{ fSignature = signature;
									  fSignatureChecked = true; }

			BObjectList<LPItem, true>& Drawer() { return fDrawer; }

private:
			int32				fKind;
			BString				fPath;
			BString				fLabel;
			BString				fIconName;
			BString				fSignature;
			bool				fSignatureChecked;
			node_ref			fNode;
			bool				fNodeChecked;
			BString				fLauncherFolder;
			bool				fLauncherChecked;
			BBitmap*			fIcon[2];
			BObjectList<LPItem, true> fDrawer;
};

typedef BObjectList<LPItem, true> LPItemList;


// Lays out buttons and drawer tabs, shared by the pad and the drawers.
class LPMetrics {
public:
								LPMetrics();

			float				iconSize;
			float				buttonWidth;
			float				buttonHeight;
			float				tabHeight;		// tab bar + gap below
			float				tabBarHeight;
			float				bevel;
			float				iconTop;
			float				wellInset;
			float				radius;			// corner radius of objects
			float				gap;
			float				lampSize;
			float				arrowWidth;
			float				separatorWidth;
			bool				labels;
};


// A running application, as Deskbar's team list sees it.
class LPRunningApp {
public:
								LPRunningApp();
								~LPRunningApp();

			const BBitmap*		Icon(int32 size);

			BList				teams;
			BString				signature;
			BString				name;
			BString				path;
			BBitmap*			icon[2];
			node_ref			node;		// the running executable
			bool				hasNode;
			BString				resolvedPath;	// links resolved
};

typedef BObjectList<LPRunningApp, true> LPRunningList;


void			DrawLaunchPadBar(BView* view, BRect frame,
					const LPMetrics& metrics, bool arrow, bool open);
void			DrawLaunchPadButton(BView* view, BRect frame, LPItem* item,
					const LPMetrics& metrics, bool pressed);
void			DrawLaunchPadObject(BView* view, BRect frame,
					const BBitmap* icon, const char* label,
					const LPMetrics& metrics, bool pressed, bool running,
					bool hover = false, float lift = 0, bool lampLit = true);


class TLaunchPadView : public BView {
public:
								TLaunchPadView(TBarView* barView);
	virtual						~TLaunchPadView();

	virtual	void				AttachedToWindow();
	virtual	void				DetachedFromWindow();
	virtual	void				Draw(BRect updateRect);
	virtual	void				MouseDown(BPoint where);
	virtual	void				MouseMoved(BPoint where, uint32 transit,
									const BMessage* dragMessage);
	virtual	void				MouseUp(BPoint where);
	virtual	void				MessageReceived(BMessage* message);
	virtual	void				GetPreferredSize(float* width, float* height);

			void				Relayout();
			void				SetMaxWidth(float width);
			// height of the drawer bar over each object, 0 for none
			void				SetTabBar(float height);
	static	float				TabBarGap() { return 2; }
			void				SaveItems();
			void				CloseDrawer();
			bool				ContainsScreenPoint(BPoint screenWhere);

			// pop-up from the bottom screen edge
			void				SetRestingPosition(BPoint topLeft);
			bool				IsAnimating() const
									{ return fAnimationStep >= 0; }

	static	void				PerformAction(LPItem* item,
									const BMessage* refs = NULL);
	static	void				ShowShutdownAlert();

private:
	enum {
		kSlotDocked = 0,
		kSlotRunning,
		kSlotPageLeft,
		kSlotPageRight,
		kSlotShredder
	};

	struct Slot {
		int32	type;
		int32	index;		// into fItems or fUndocked
		BRect	frame;		// the whole cell, tab strip included
	};

			BRect				_ButtonFrame(int32 slot) const;
			BRect				_TabStrip(int32 slot) const;
			BRect				_BarFrame(int32 slot) const;
			bool				_SlotContains(int32 slot, BPoint where) const;
			int32				_SlotAt(BPoint where) const;
			int32				_DockIndexAt(BPoint where) const;
			LPRunningApp*		_RunningFor(LPItem* item) const;
			LPRunningApp*		_AppForSlot(int32 slot) const;
			LPItem*				_DockedForApp(LPRunningApp* app) const;
	static	bool				_Matches(LPItem* item, LPRunningApp* app);
			bool				_SlotHasDrawer(int32 slot) const;

			void				_LoadItems();
			void				_AddDefaultItems();
			void				_RefreshTeams();
			void				_LayoutSlots();
			void				_OpenDrawer(int32 slot);
			void				_UpdateDrawer();
			void				_HandleDrop(BMessage* message, BPoint where);
			void				_AddRefs(const BMessage* message, int32 index);
			void				_MoveDocked(int32 from, int32 to);
			void				_Remove(int32 index);
			void				_Keep(LPRunningApp* app, int32 index);
			void				_ActivateApp(LPRunningApp* app);
			void				_ShowContextMenu(BPoint where, int32 slot);
			void				_Changed(bool save = true);

			void				_Pulse();
			bool				_IsCovered(bool anyOrder = false);
			void				_PopUp();
			void				_Lower();
			bool				_InOwnWindow(BPoint screenWhere);
			void				_UpdateShredder();

			// the "alive" touches
			void				_SetHover(int32 slot, int32 tab);
			void				_ToggleDrawer(int32 slot);
			int32				_DropTarget(BPoint where,
									const BMessage* message,
									int32* _dockIndex) const;
			float				_DockBoundary(int32 index) const;
			BRect				_DropMarkerFrame(int32 index) const;
			void				_SetDropIndex(int32 index);
			void				_StartDrawerSlide();
			void				_SlideDrawer();
			int32				_CountWindowsOf(const char* signature) const;
			void				_StartLaunchFeedback(const BString& signature,
									const char* path = NULL);
			void				_UpdateLaunchFeedback();
			void				_LaunchAsync(LPItem* item,
									bool bySignature = false);

private:
			TBarView*			fBarView;
			LPItemList			fItems;
			LPRunningList		fRunning;
			BList				fUndocked;		// LPRunningApp*, not owned
			BObjectList<Slot, true> fSlots;
			BList				fSeparators;	// BRect*, owned
			LPMetrics			fMetrics;
			float				fMaxWidth;
			int32				fPage;
			int32				fPageSize;
			int32				fPageCount;

			int32				fPressed;		// slot
			bool				fPressedInside;
			bool				fDragging;
			BPoint				fMouseDownWhere;

			TDrawerWindow*		fDrawer;
			BString				fDrawerSignature;

			BMessageRunner*		fPulse;
			BMessageRunner*		fAnimation;
			int32				fAnimationStep;
			BPoint				fRestingPosition;
			bool				fRaised;
			bool				fShredderFull;
			int32				fPulseCount;
			bigtime_t			fAttachTime;
			bigtime_t			fMenuRepaint;
			uint32				fLastButtons;

			int32				fHover;			// slot under the mouse
			int32				fHoverTab;
			BString				fLaunching;		// signature
			BString				fLaunchPath;	// docked program, if any
			bigtime_t			fLaunchStart;
			int32				fLaunchWindows;
			BMessageRunner*		fDrawerSlide;
			int32				fDrawerSlideStep;
			BRect				fDrawerFinal;
			int32				fDropIndex;		// drop marker, or -1
			bool				fAnimatingOut;
			float				fTabBar;
};


#endif	// LAUNCHPAD_H
