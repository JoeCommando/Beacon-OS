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
#ifndef WARP_DECORATOR_H
#define WARP_DECORATOR_H


#include "DecorManager.h"
#include "SATDecorator.h"


class ServerBitmap;


class WarpDecorAddOn : public DecorAddOn {
public:
								WarpDecorAddOn(image_id id, const char* name);
	virtual						~WarpDecorAddOn();

	virtual	WindowBehaviour*	AllocateWindowBehaviour(Window* window);

protected:
	virtual Decorator*			_AllocateDecorator(DesktopSettings& settings,
									BRect rect,	Desktop* desktop);
};


class WarpDecorator : public SATDecorator {
public:
								WarpDecorator(DesktopSettings& settings,
									BRect frame, Desktop* desktop);
	virtual						~WarpDecorator();

	virtual	void				Draw(BRect updateRect);
	virtual	void				Draw();

	virtual	Region				RegionAt(BPoint where, int32& tab) const;

	virtual	void				UpdateColors(DesktopSettings& settings);

	// Beacon: the system menu button at the left of each title bar
			bool				SystemMenuAt(BPoint where, int32& tab) const;
			BRect				SystemMenuRect(int32 tab) const;

protected:
	virtual	void				_DoLayout();
	virtual	void				_DoTabLayout();

	virtual	void				_DrawFrame(BRect rect);
	virtual	void				_DrawTab(Decorator::Tab* tab, BRect rect);
	virtual	void				_DrawTitle(Decorator::Tab* tab, BRect rect);
	virtual	void				_DrawButtons(Decorator::Tab* tab,
									const BRect& invalid);
	virtual	void				_DrawClose(Decorator::Tab* tab, bool direct,
									BRect rect);
	virtual	void				_DrawZoom(Decorator::Tab* tab, bool direct,
									BRect rect);
	virtual	void				_DrawMinimize(Decorator::Tab* tab, bool direct,
									BRect rect);

	virtual	void				_MoveBy(BPoint offset);
	virtual	void				_ResizeBy(BPoint offset, BRegion* dirty);

	virtual	void				_SetFocus(Decorator::Tab* tab);
	virtual	bool				_SetTabLocation(Decorator::Tab* tab,
									float location, bool isShifting,
									BRegion* updateRegion = NULL);
	virtual	bool				_MoveTab(int32 from, int32 to, bool isMoving,
									BRegion* updateRegion = NULL);

	virtual	void				_GetFootprint(BRegion* region);

	// Beacon: a tab that can carry its program's 16 px icon, which the
	// client sends with BWindow::SetDecoratorSettings()
	virtual	Decorator::Tab*		_AllocateNewTab();
	virtual	bool				_SetSettings(const BMessage& settings,
									BRegion* updateRegion = NULL);

private:
			float				_TitleHeight() const;
			BRect				_SystemMenuRect(const Decorator::Tab* tab)
									const;
			void				_DrawRaised(BRect rect, bool pressed,
									const rgb_color& behind);
			void				_DrawGlyph(int32 glyph, BRect rect,
									bool pressed);
			void				_DrawSystemMenu(Decorator::Tab* tab);
			void				_DrawRing(BRect rect, const rgb_color& topLeft,
									const rgb_color& bottomRight);
			rgb_color			_TitleColor(Decorator::Tab* tab);
			bool				_IsZoomed(Decorator::Tab* tab) const;

private:
			Desktop*			fWarpDesktop;
			rgb_color			fFaceColor;
			rgb_color			fLightColor;
			rgb_color			fShadowColor;
			rgb_color			fDarkColor;

			rgb_color			fActiveTitleColor;
			rgb_color			fActiveTextColor;
			rgb_color			fInactiveTitleColor;
			rgb_color			fInactiveTextColor;
			rgb_color			fHighlightTitleColor;
};


#endif	// WARP_DECORATOR_H
