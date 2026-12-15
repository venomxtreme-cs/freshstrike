/***
*
*	Copyright (c) 1996-2002, Valve LLC. All rights reserved.
*
*	This product contains software technology licensed from Id
*	Software, Inc. ("Id Technology").  Id Technology (c) 1996 Id Software, Inc.
*	All Rights Reserved.
*
*   Use, distribution, and modification of this source code and/or resulting
*   object code is restricted to non-commercial enhancements to products from
*   Valve LLC.  All other use, distribution, or modification is prohibited
*   without written permission from Valve LLC.
*
****/

#ifndef IVOICETWEAK_H
#define IVOICETWEAK_H

/*
 * NextClient overlay delta (docs/ENGINE_PATCHES.md):
 *   - adds MicBoost = 2 to VoiceTweakControl
 *   - appends GetSpeakingVolume to IVoiceTweak_s; the shipped engine fills
 *     all five pointers (gVoiceApi is 0x28 bytes) and the in-game voice
 *     options UI calls the fifth entry for the microphone level meter.
 *     The first four entries keep the stock layout, so stock callers are
 *     unaffected. Everything else is stock FWGS at the pinned commit.
 */

// These provide access to the voice controls.
typedef enum
{
	MicrophoneVolume = 0,		// values 0-1.
	OtherSpeakerScale,			// values 0-1. Scales how loud other players are.
	MicBoost					// 0 or 1; doubles the microphone input gain.
} VoiceTweakControl;

typedef struct IVoiceTweak_s
{
	// These turn voice tweak mode on and off. While in voice tweak mode, the user's voice is echoed back
	// without sending to the server.
	int	(*StartVoiceTweakMode)( void );	// Returns 0 on error.
	void	(*EndVoiceTweakMode)( void );

	// Get/set control values.
	void	(*SetControlFloat)( VoiceTweakControl iControl, float value );
	float	(*GetControlFloat)( VoiceTweakControl iControl );

	// Current loopback microphone peak (0..32768), 0 when tweak mode is inactive.
	int	(*GetSpeakingVolume)( void );
} IVoiceTweak;

#endif//IVOICETWEAK_H
