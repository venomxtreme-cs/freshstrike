/*
android_nosdl.c - android backend
Copyright (C) 2016-2019 mittorn

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.
*/

/*
 * NextClient overlay delta (docs/ENGINE_PATCHES.md):
 *   - adds the optional app-shell JNI hooks (presencePost / restartGame)
 *   - derives XASH3D_GAMELIBDIR from the loaded libxash.so directory when the
 *     launcher did not provide one, so the typed GameUI host can dlopen
 *     libGameUI.so, libvgui2.so and the other game libraries next to libxash
 */

#include "platform/platform.h"
#include "input.h"
#include "client.h"
#include "sound.h"
#include "errno.h"
#include <pthread.h>
#include <sys/prctl.h>
#include <dlfcn.h>
#include <stdlib.h>
#include <string.h>

#include <android/log.h>
#include <jni.h>
#if XASH_SDL
#include <SDL.h>
#endif // XASH_SDL

struct jnimethods_s
{
	JNIEnv *env;
	jobject activity;
	jclass actcls;
	jmethodID loadAndroidID;
	jmethodID getAndroidID;
	jmethodID saveAndroidID;
	jmethodID getWindowInsets;
	// NextClient app-shell hooks, see platform.h
	jmethodID presencePost;
	jmethodID restartGame;
} jni;

static void Android_SetupGameLibDir( void )
{
	const char *cur = getenv( "XASH3D_GAMELIBDIR" );

	if( cur && *cur )
		return;

	Dl_info info;
	if( dladdr((void *)Android_SetupGameLibDir, &info ) && info.dli_fname )
	{
		const char *slash = strrchr( info.dli_fname, '/' );

		if( slash && slash != info.dli_fname )
		{
			char dir[1024];
			size_t len = (size_t)( slash - info.dli_fname );

			if( len < sizeof( dir ))
			{
				memcpy( dir, info.dli_fname, len );
				dir[len] = '\0';
				setenv( "XASH3D_GAMELIBDIR", dir, 1 );
			}
		}
	}
}

void Android_Init( void )
{
	Android_SetupGameLibDir();
	memset( &jni, 0, sizeof( jni ));

#if XASH_SDL
	jni.env = (JNIEnv *)SDL_AndroidGetJNIEnv();
	jni.activity = (jobject)SDL_AndroidGetActivity();
	jni.actcls = (*jni.env)->GetObjectClass( jni.env, jni.activity );
	jni.loadAndroidID = (*jni.env)->GetMethodID( jni.env, jni.actcls, "loadAndroidID", "()Ljava/lang/String;" );
	jni.getAndroidID = (*jni.env)->GetMethodID( jni.env, jni.actcls, "getAndroidID", "()Ljava/lang/String;" );
	jni.saveAndroidID = (*jni.env)->GetMethodID( jni.env, jni.actcls, "saveAndroidID", "(Ljava/lang/String;)V" );
	jni.getWindowInsets = (*jni.env)->GetMethodID( jni.env, jni.actcls, "getWindowInsets", "()[F" );

	// NextClient hooks. These are optional: an activity without them simply leaves
	// the method IDs NULL and the wrappers below stay silent. A failed GetMethodID
	// leaves a pending NoSuchMethodError in ART, and looking up the next method
	// while one is pending aborts the process (AssertNoPendingExceptionForNewException),
	// so clear it after every optional lookup.
	jni.presencePost = (*jni.env)->GetMethodID( jni.env, jni.actcls, "presencePost", "(Ljava/lang/String;)V" );
	if( (*jni.env)->ExceptionCheck( jni.env ))
		(*jni.env)->ExceptionClear( jni.env );
	jni.restartGame = (*jni.env)->GetMethodID( jni.env, jni.actcls, "restartGame", "()V" );
	if( (*jni.env)->ExceptionCheck( jni.env ))
		(*jni.env)->ExceptionClear( jni.env );
#endif // !XASH_SDL
}

/*
========================
Android_GetNativeObject
========================
*/

void *Android_GetNativeObject( const char *name )
{
	if( !strcasecmp( name, "JNIEnv" ) )
	{
		return (void *)jni.env;
	}
	else if( !strcasecmp( name, "ActivityClass" ) )
	{
		return (void *)jni.actcls;
	}

	return NULL;
}

/*
========================
Android_GetAndroidID
========================
*/
const char *Android_GetAndroidID( void )
{
	static char id[32];

	if( !COM_StringEmpty( id ))
		return id;

	jstring resultJNIStr = (*jni.env)->CallObjectMethod( jni.env, jni.activity, jni.getAndroidID );
	const char *resultCStr = (*jni.env)->GetStringUTFChars( jni.env, resultJNIStr, NULL );
	Q_strncpy( id, resultCStr, sizeof( id ) );
	(*jni.env)->ReleaseStringUTFChars( jni.env, resultJNIStr, resultCStr );
	(*jni.env)->DeleteLocalRef( jni.env, resultJNIStr );

	return id;
}

/*
========================
Android_LoadID
========================
*/
const char *Android_LoadID( void )
{
	static char id[32];
	jstring resultJNIStr = (*jni.env)->CallObjectMethod( jni.env, jni.activity, jni.loadAndroidID );
	const char *resultCStr = (*jni.env)->GetStringUTFChars( jni.env, resultJNIStr, NULL );
	Q_strncpy( id, resultCStr, sizeof( id ) );
	(*jni.env)->ReleaseStringUTFChars( jni.env, resultJNIStr, resultCStr );
	(*jni.env)->DeleteLocalRef( jni.env, resultJNIStr );

	return id;
}

/*
========================
Android_SaveID
========================
*/
void Android_SaveID( const char *id )
{
	jstring JStr = (*jni.env)->NewStringUTF( jni.env, id );
	(*jni.env)->CallVoidMethod( jni.env, jni.activity, jni.saveAndroidID, JStr );
	(*jni.env)->DeleteLocalRef( jni.env, JStr );
}

/*
========================
Android_ShellExecute
========================
*/
void Platform_ShellExecute( const char *path, const char *parms )
{
#if XASH_SDL
	SDL_OpenURL( path );
#endif // XASH_SDL
}

/*
========================
Android_GetWindowInsets
========================
*/
void Android_GetWindowInsets( float insets[4] )
{
	jfloatArray result = (*jni.env)->CallObjectMethod( jni.env, jni.activity, jni.getWindowInsets );
	(*jni.env)->GetFloatArrayRegion( jni.env, result, 0, 4, insets );
	(*jni.env)->DeleteLocalRef( jni.env, result );
}

/*
=======================
Android_PresencePost
NextClient: ship the "in game / map" presence payload to the app shell.
=======================
*/
void Android_PresencePost( const char *payload )
{
	jstring jpayload;

	if( !jni.env || !jni.presencePost || COM_StringEmpty( payload ))
		return;

	jpayload = (*jni.env)->NewStringUTF( jni.env, payload );
	(*jni.env)->CallVoidMethod( jni.env, jni.activity, jni.presencePost, jpayload );
	(*jni.env)->DeleteLocalRef( jni.env, jpayload );
}

/*
=======================
Android_RestartGame
NextClient: restart the engine from inside the activity (no process kill).
=======================
*/
void Android_RestartGame( void )
{
	if( !jni.env || !jni.restartGame )
		return;

	(*jni.env)->CallVoidMethod( jni.env, jni.activity, jni.restartGame );
}
