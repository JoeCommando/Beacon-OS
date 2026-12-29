/*
 * Copyright 2005-2008, Jérôme Duval, jerome.duval@free.fr.
 * Distributed under the terms of the MIT License.
 */
#ifndef _WINDOW_PRIVATE_H
#define _WINDOW_PRIVATE_H


#include <Window.h>


/* Private window looks */

const window_look kDesktopWindowLook = window_look(4);
const window_look kLeftTitledWindowLook = window_look(25);

/* Private window feels */

const window_feel kDesktopWindowFeel = window_feel(1024);
const window_feel kMenuWindowFeel = window_feel(1025);
const window_feel kWindowScreenFeel = window_feel(1026);
const window_feel kPasswordWindowFeel = window_feel(1027);
const window_feel kOffscreenWindowFeel = window_feel(1028);

/* Private window types */

const window_type kWindowScreenWindow = window_type(1026);

/* Private window flags */

const uint32 kWindowScreenFlag = 0x10000;
const uint32 kAcceptKeyboardFocusFlag = 0x40000;
	// Accept keyboard input even if B_AVOID_FOCUS is set

/* Private window messages */

const uint32 kMsgWindowSystemMenu = '_WSM';
// Beacon: BWindow sends its program's 16x16 B_RGBA32 mini icon to the
// decorator with SetDecoratorSettings(), once, when it is first shown:
// "be:warp icon" (B_RAW_TYPE), "be:warp title" (string). WarpDecorator
// shows it in the system menu button; other decorators ignore it.
const uint32 kMsgWindowIcon = '_WIc';
	// Beacon: app_server (WarpDecorator) asks the window to show its system
	// menu. "frame" (BRect, screen) is the system menu button, "where"
	// (BPoint, screen) is where the menu opens, "clicks" (int32).

#endif // _WINDOW_PRIVATE_H
