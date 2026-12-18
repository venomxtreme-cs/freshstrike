/*
 * host_runtime.h - shared state of the typed VGUI2 / GameUI host
 *
 * The host only talks to libvgui2 / libGameUI through the public SDK
 * interfaces (vgui2::ISurfaceNext, IVGui, IPanel, IInputInternal, IBaseUI,
 * IGameUI, IGameConsole, ...).  No raw vtable offsets are used anywhere.
 */
#ifndef FRESHSTRIKE_HOST_RUNTIME_H
#define FRESHSTRIKE_HOST_RUNTIME_H

#include <stddef.h>
#include <stdint.h>
#include <vector>

#include <Color.h>
#include <KeyValues.h>
#include <vgui/VGUI2.h>
#include <vgui/ISurface.h>
#include <vgui/ISurfaceNext.h>
#include <vgui/IVGui.h>
#include <vgui/IPanel.h>
#include <vgui/IClientPanel.h>
#include <vgui/IInput.h>
#include <vgui/IInputInternal.h>
#include <vgui/ILocalize.h>
#include <vgui/IScheme.h>
#include <vgui/ISystem.h>
#include <vgui/ISurface.h>
#include <IBaseUI.h>
#include <IGameUI.h>
#include <IGameConsole.h>
#include <IGameUIFuncs.h>
#include <IEngineVGui.h>
#include <goldsrc/client_api.h>

/* Stock engine-side VGUI support ABI (engine/vgui_api.h). */
#include <vgui_api.h>

struct HostRuntime
{
	/* libvgui2 / libGameUI typed interfaces */
	vgui2::ISurfaceNext   *surface;
	vgui2::IVGui          *ivgui;
	vgui2::IPanel         *ipanel;
	vgui2::IInput         *input;
	vgui2::IInputInternal *inputInternal;
	vgui2::ILocalize      *localize;
	vgui2::ISchemeManager *scheme;
	vgui2::ISystem        *system;
	IBaseUI               *baseUI;
	IEngineVGui           *engineVGui;
	IGameUIFuncs          *gameUIFuncs;
	IGameUI               *gameUI;
	IGameConsole          *gameConsole;

	/* engine callback table (goldsrc ABI, identical layout to engine gEngfuncs) */
	goldsrc::cl_enginefunc_t *engfuncs;

	/* drawing callbacks obtained by GetVGUISupportAPI() */
	vgui_support_api_t drawApi;
	bool haveDrawApi;

	/* panel tree */
	vgui2::VPANEL embeddedPanel;
	vgui2::VPANEL rootPanel;
	vgui2::VPANEL gameUIPanel;
	vgui2::VPANEL clientPanel;

	/* module handles */
	void *modFilesystem;
	void *modVgui2;
	void *modGameUI;
	void *modVguiSupport;

	/* state */
	bool startupTried;
	bool started;
	bool gameUIStarted;
	bool gameConsoleInitialized;
	int width;
	int height;
	/* logical UI metrics: height 660, width = round(width/scale) */
	float uiScale;
	int logicalWidth;
	int logicalHeight;
	const char *clientlib;
};

extern HostRuntime g_host;

/* host_surface.cpp */
class HostSurface;
HostSurface *HostSurface_Create( void );

/* host_interfaces.cpp */
IBaseUI *HostBaseUI_Create( void );
IEngineVGui *HostEngineVGui_Create( void );
IGameUIFuncs *HostGameUIFuncs_Create( void );
void HostGameUIFuncs_SetEngfuncs( goldsrc::cl_enginefunc_t *engfuncs );
IBaseInterface *HostCreateInterface( const char *name, int *returnCode );
vgui2::VPANEL HostCreateRootPanel( const char *name );

/* KeyValues::deleteThis is resolved from libvgui2 at runtime (see glue) so this
 * module never imports libvgui2 symbols at dlopen time. */
void HostDeleteKeyValues( KeyValues *kv );

/* vgui2_glue.cpp */
void *HostResolveInterface( const char *version );
void HostInitInterfaces( CreateInterfaceFn fsFactory, CreateInterfaceFn vgui2Factory, CreateInterfaceFn gameUIFactory );
void HostUpdateScreenSize( int width, int height );
void HostRunFrame( void );
void HostPaint( void );
void HostShutdown( void );
void HostActivateGameUI( void );
void HostHideGameUI( void );
int  HostIsGameUIActive( void );

/* vgui2_input.cpp */
void HostMouse( int action, int code );
void HostKey( int action, int code );
void HostMouseMove( int x, int y );
void HostTextInput( const char *text );
void HostInputSetFrameTime( uint32_t ticks );

/* vgui2_log.h helpers */
#include "vgui2_log.h"

#endif /* FRESHSTRIKE_HOST_RUNTIME_H */
