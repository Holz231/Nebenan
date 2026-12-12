// SPDX-License-Identifier: MIT

// The first gamepad of the computer for the demo, see gamepad.h. On Windows XInput, loaded at the first call so that the
// demo links without it and starts on a computer that has none of its libraries.

#include "gamepad.h"

#include <math.h>
#include <string.h>

#if defined( _WIN32 )

#include <windows.h>

// The two structures of XInputGetState, as xinput.h has them
typedef struct PadState
{
	WORD buttons;
	BYTE leftTrigger, rightTrigger;
	SHORT leftX, leftY, rightX, rightY;
} PadState;

typedef struct PadPacket
{
	DWORD packet;
	PadState pad;
} PadPacket;

typedef DWORD( WINAPI* PadGetState )( DWORD, PadPacket* );

static PadGetState padGetState = NULL;
static int padLooked = 0;

static void Stick( SHORT x, SHORT y, float* outX, float* outY )
{
	const float dead = 0.25f;
	float fx = (float)x / 32767.0f, fy = (float)y / 32767.0f;
	float length = sqrtf( fx * fx + fy * fy );
	if ( length <= dead )
	{
		*outX = 0.0f;
		*outY = 0.0f;
		return;
	}
	float scaled = fminf( ( length - dead ) / ( 1.0f - dead ), 1.0f );
	*outX = fx / length * scaled;
	*outY = fy / length * scaled;
}

int DemoReadGamepad( DemoGamepad* pad )
{
	memset( pad, 0, sizeof( *pad ) );
	if ( padLooked == 0 )
	{
		padLooked = 1;
		const char* names[] = { "xinput1_4.dll", "xinput1_3.dll", "xinput9_1_0.dll" };
		for ( int i = 0; i < 3 && padGetState == NULL; ++i )
		{
			HMODULE library = LoadLibraryA( names[i] );
			if ( library != NULL )
			{
				padGetState = (PadGetState)(void*)GetProcAddress( library, "XInputGetState" );
			}
		}
	}
	if ( padGetState == NULL )
	{
		return 0;
	}
	for ( DWORD user = 0; user < 4; ++user )
	{
		PadPacket packet;
		memset( &packet, 0, sizeof( packet ) );
		if ( padGetState( user, &packet ) == ERROR_SUCCESS )
		{
			Stick( packet.pad.leftX, packet.pad.leftY, &pad->leftX, &pad->leftY );
			Stick( packet.pad.rightX, packet.pad.rightY, &pad->rightX, &pad->rightY );
			pad->leftTrigger = (float)packet.pad.leftTrigger / 255.0f;
			pad->rightTrigger = (float)packet.pad.rightTrigger / 255.0f;
			pad->buttons = packet.pad.buttons;
			return 1;
		}
	}
	return 0;
}

#else

int DemoReadGamepad( DemoGamepad* pad )
{
	memset( pad, 0, sizeof( *pad ) );
	return 0;
}

#endif
