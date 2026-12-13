// SPDX-License-Identifier: MIT

// The first gamepad of the computer for the demo: XInput on Windows, none elsewhere

#pragma once

#ifdef __cplusplus
extern "C"
{
#endif

// The sticks from -1 to 1, right and up positive, past a dead zone of a quarter and scaled so that they begin at zero
// there; the triggers from 0 to 1; the buttons as XInput has them
typedef struct DemoGamepad
{
	float leftX, leftY, rightX, rightY;
	float leftTrigger, rightTrigger;
	unsigned buttons;
} DemoGamepad;

// The state of the first gamepad that is plugged in, 0 without one
int DemoReadGamepad( DemoGamepad* pad );

#ifdef __cplusplus
}
#endif
