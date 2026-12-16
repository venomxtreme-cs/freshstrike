/*
 * host_interfaces.cpp - host container panels + engine-facing interfaces
 *
 * HostContainerPanel implements IClientPanel for the root / GameUI / client
 * VGUI containers.  The other classes provide IBaseUI, IEngineVGui and
 * IGameUIFuncs through the typed SDK headers.
 */
#include "host_runtime.h"

#include <stdio.h>
#include <string.h>
#include <strings.h>

#include <keydefs.h>
#include <vgui_controls/Controls.h>

#include "vgui2_log.h"

/* ------------------------------------------------------------------ */
/* Container panel                                                     */
/* ------------------------------------------------------------------ */

class HostContainerPanel : public vgui2::IClientPanel
{
public:
	HostContainerPanel( const char *name )
	{
		m_vpanel = 0;
		m_name = name;
	}

	void Attach( vgui2::VPANEL vpanel )
	{
		m_vpanel = vpanel;
		if( g_host.ipanel )
			g_host.ipanel->Init( vpanel, this );
	}

	vgui2::VPANEL GetVPanel() override { return m_vpanel; }

	void Think() override
	{
		/*
		 * ISurface::SolveTraverse already recurses through the panel tree and
		 * calls IPanel::Think for every visible panel.  Walking the children
		 * here as well would invoke each OnThink twice per frame (breaking key
		 * repeat and animation timing), so containers only group panels.
		 */
	}

	void PerformApplySchemeSettings() override
	{
	}

	void PaintTraverse( bool forceRepaint, bool allowForce ) override
	{
		if( !g_host.ipanel || !m_vpanel )
			return;
		int count = g_host.ipanel->GetChildCount( m_vpanel );
		for( int i = 0; i < count; ++i )
		{
			vgui2::VPANEL child = g_host.ipanel->GetChild( m_vpanel, i );
			if( !g_host.ipanel->IsVisible( child ))
				continue;
			if( g_host.surface && !g_host.surface->ShouldPaintChildPanel( child ))
				continue;
			g_host.ipanel->PaintTraverse( child, forceRepaint, allowForce );
		}
	}

	void Repaint() override
	{
	}

	vgui2::VPANEL IsWithinTraverse( int x, int y, bool traversePopups ) override
	{
		if( !g_host.ipanel || !m_vpanel )
			return 0;

		int count = g_host.ipanel->GetChildCount( m_vpanel );
		if( traversePopups )
		{
			for( int i = count - 1; i >= 0; --i )
			{
				vgui2::VPANEL child = g_host.ipanel->GetChild( m_vpanel, i );
				if( !g_host.ipanel->IsPopup( child ) || !g_host.ipanel->IsVisible( child ))
					continue;
				vgui2::VPANEL hit = g_host.ipanel->IsWithinTraverse( child, x, y, true );
				if( hit )
					return hit;
			}
		}
		for( int i = count - 1; i >= 0; --i )
		{
			vgui2::VPANEL child = g_host.ipanel->GetChild( m_vpanel, i );
			if( g_host.ipanel->IsPopup( child ) || !g_host.ipanel->IsVisible( child ))
				continue;
			vgui2::VPANEL hit = g_host.ipanel->IsWithinTraverse( child, x, y, traversePopups );
			if( hit )
				return hit;
		}
		return 0;
	}

	void GetInset( int &top, int &left, int &right, int &bottom ) override
	{
		top = left = right = bottom = 0;
	}

	void GetClipRect( int &x0, int &y0, int &x1, int &y1 ) override
	{
		x0 = y0 = x1 = y1 = 0;
		if( g_host.ipanel && m_vpanel )
			g_host.ipanel->GetClipRect( m_vpanel, x0, y0, x1, y1 );
	}

	void OnChildAdded( vgui2::VPANEL child ) override
	{
		(void)child;
	}

	void OnSizeChanged( int newWide, int newTall ) override
	{
		(void)newWide; (void)newTall;
	}

	void InternalFocusChanged( bool lost ) override
	{
		(void)lost;
	}

	bool RequestInfo( KeyValues *outputData ) override
	{
		(void)outputData;
		return false;
	}

	void RequestFocus( int direction ) override
	{
		(void)direction;
	}

	bool RequestFocusPrev( vgui2::VPANEL existingPanel ) override
	{
		(void)existingPanel;
		return false;
	}

	bool RequestFocusNext( vgui2::VPANEL existingPanel ) override
	{
		(void)existingPanel;
		return false;
	}

	void OnMessage( const KeyValues *params, vgui2::VPANEL ifromPanel ) override
	{
		// Container panels only group real panels; the sender owns params and
		// frees it after delivery, so this must not take ownership of it.
		(void)params;
		(void)ifromPanel;
	}

	vgui2::VPANEL GetCurrentKeyFocus() override
	{
		return 0;
	}

	int GetTabPosition() override
	{
		return 0;
	}

	const char *GetName() override
	{
		return m_name;
	}

	const char *GetClassName() override
	{
		return "HostContainerPanel";
	}

	vgui2::HScheme GetScheme() override
	{
		return 0;
	}

	bool IsProportional() override
	{
		return false;
	}

	bool IsAutoDeleteSet() override
	{
		return false;
	}

	void DeletePanel() override
	{
	}

	void *QueryInterface( vgui2::EInterfaceID id ) override
	{
		(void)id;
		return nullptr;
	}

	vgui2::Panel *GetPanel() override
	{
		return nullptr;
	}

	const char *GetModuleName() override
	{
		return "vgui2_support";
	}

private:
	vgui2::VPANEL m_vpanel;
	const char *m_name;
};

static HostContainerPanel *CreateContainer( const char *name )
{
	HostContainerPanel *panel = new HostContainerPanel( name );
	vgui2::VPANEL vp = g_host.ivgui ? g_host.ivgui->AllocPanel() : 0;
	panel->Attach( vp );
	return panel;
}

vgui2::VPANEL HostCreateRootPanel( const char *name )
{
	HostContainerPanel *panel = CreateContainer( name );
	return panel ? panel->GetVPanel() : 0;
}

/* ------------------------------------------------------------------ */
/* IBaseUI                                                             */
/* ------------------------------------------------------------------ */

class HostBaseUI : public IBaseUI
{
public:
	void Initialize( CreateInterfaceFn *pFactories, int iNumFactories ) override
	{
		(void)pFactories; (void)iNumFactories;
	}

	void Start( goldsrc::cl_enginefunc_t *pEngfuncs, int iVersion ) override
	{
		(void)pEngfuncs; (void)iVersion;
	}

	void Shutdown() override
	{
		HostShutdown();
	}

	int Key_Event( int down, int keynum, const char *pszCurrentBinding ) override
	{
		(void)pszCurrentBinding;
		HostKey( down ? 1 : 2, keynum );
		return 0;
	}

	void CallEngineSurfaceAppHandler( void *pEvent, void *pUserData ) override
	{
		(void)pEvent; (void)pUserData;
	}

	void Paint( int x, int y, int right, int bottom ) override
	{
		(void)x; (void)y; (void)right; (void)bottom;
		HostPaint();
	}

	void HideGameUI() override
	{
		HostHideGameUI();
	}

	void ActivateGameUI() override
	{
		HostActivateGameUI();
	}

	void HideConsole() override
	{
		if( g_host.gameConsole )
			g_host.gameConsole->Hide();
	}

	void ShowConsole() override
	{
		if( g_host.gameConsole )
			g_host.gameConsole->Activate();
	}
};

/* ------------------------------------------------------------------ */
/* IEngineVGui                                                         */
/* ------------------------------------------------------------------ */

class HostEngineVGui : public IEngineVGui
{
public:
	vgui2::VPANEL GetPanel( VGuiPanel_t type ) override
	{
		switch( type )
		{
		case PANEL_ROOT:      return g_host.rootPanel;
		case PANEL_GAMEUIDLL: return g_host.gameUIPanel;
		case PANEL_CLIENTDLL: return g_host.clientPanel;
		default: break;
		}
		return 0;
	}
};

/* ------------------------------------------------------------------ */
/* IGameUIFuncs                                                        */
/* ------------------------------------------------------------------ */

static const struct HostKeyName
{
	int key;
	const char *name;
} kHostKeyNames[] =
{
	{ K_TAB, "TAB" }, { K_ENTER, "ENTER" }, { K_ESCAPE, "ESCAPE" },
	{ K_SPACE, "SPACE" }, { K_BACKSPACE, "BACKSPACE" },
	{ K_UPARROW, "UPARROW" }, { K_DOWNARROW, "DOWNARROW" },
	{ K_LEFTARROW, "LEFTARROW" }, { K_RIGHTARROW, "RIGHTARROW" },
	{ K_ALT, "ALT" }, { K_CTRL, "CTRL" }, { K_SHIFT, "SHIFT" },
	{ K_F1, "F1" }, { K_F2, "F2" }, { K_F3, "F3" }, { K_F4, "F4" },
	{ K_F5, "F5" }, { K_F6, "F6" }, { K_F7, "F7" }, { K_F8, "F8" },
	{ K_F9, "F9" }, { K_F10, "F10" }, { K_F11, "F11" }, { K_F12, "F12" },
	{ K_INS, "INS" }, { K_DEL, "DEL" }, { K_PGDN, "PGDN" },
	{ K_PGUP, "PGUP" }, { K_HOME, "HOME" }, { K_END, "END" },
	{ K_CAPSLOCK, "CAPSLOCK" }, { K_SCROLLLOCK, "SCROLLLOCK" }, { K_PAUSE, "PAUSE" },
	{ K_KP_SLASH, "KP_SLASH" }, { K_KP_MUL, "KP_MULTIPLY" },
	{ K_KP_MINUS, "KP_MINUS" }, { K_KP_PLUS, "KP_PLUS" },
	{ K_KP_ENTER, "KP_ENTER" }, { K_KP_NUMLOCK, "KP_NUMLOCK" },
	{ '0', "0" }, { '1', "1" }, { '2', "2" }, { '3', "3" }, { '4', "4" },
	{ '5', "5" }, { '6', "6" }, { '7', "7" }, { '8', "8" }, { '9', "9" },
	{ 'a', "A" }, { 'b', "B" }, { 'c', "C" }, { 'd', "D" }, { 'e', "E" },
	{ 'f', "F" }, { 'g', "G" }, { 'h', "H" }, { 'i', "I" }, { 'j', "J" },
	{ 'k', "K" }, { 'l', "L" }, { 'm', "M" }, { 'n', "N" }, { 'o', "O" },
	{ 'p', "P" }, { 'q', "Q" }, { 'r', "R" }, { 's', "S" }, { 't', "T" },
	{ 'u', "U" }, { 'v', "V" }, { 'w', "W" }, { 'x', "X" }, { 'y', "Y" },
	{ 'z', "Z" }, { '`', "`" }, { '-', "-" }, { '=', "=" },
	{ '[', "[" }, { ']', "]" }, { '\\', "\\" }, { ';', ";" },
	{ '\'', "'" }, { ',', "," }, { '.', "." }, { '/', "/" },
	{ K_KP_INS, "KP_INS" }, { K_KP_END, "KP_END" },
	{ K_KP_DOWNARROW, "KP_DOWNARROW" }, { K_KP_PGDN, "KP_PGDN" },
	{ K_KP_LEFTARROW, "KP_LEFTARROW" }, { K_KP_5, "KP_5" },
	{ K_KP_RIGHTARROW, "KP_RIGHTARROW" }, { K_KP_HOME, "KP_HOME" },
	{ K_KP_UPARROW, "KP_UPARROW" }, { K_KP_PGUP, "KP_PGUP" },
	{ K_KP_DEL, "KP_DEL" },
};

static char s_hostKeyNames[256][24];

static void HostInitKeyNameTable()
{
	static bool init = false;
	if( init )
		return;
	init = true;
	for( int i = 0; i < 256; ++i )
	{
		if( i >= 'a' && i <= 'z' )
			snprintf( s_hostKeyNames[i], sizeof( s_hostKeyNames[i] ), "%c", i - 'a' + 'A' );
		else if( i > 32 && i < 127 )
			snprintf( s_hostKeyNames[i], sizeof( s_hostKeyNames[i] ), "%c", i );
		else
			s_hostKeyNames[i][0] = 0;
	}
	for( size_t i = 0; i < sizeof( kHostKeyNames ) / sizeof( kHostKeyNames[0] ); ++i )
	{
		int k = kHostKeyNames[i].key;
		if( k >= 0 && k < 256 )
			strncpy( s_hostKeyNames[k], kHostKeyNames[i].name, sizeof( s_hostKeyNames[k] ) - 1 );
	}
}

class HostGameUIFuncs : public IGameUIFuncs
{
public:
	HostGameUIFuncs() : m_width( 640 ), m_height( 480 )
	{
		m_mode.iWidth = 640;
		m_mode.iHeight = 480;
		m_mode.iBPP = 32;
		HostInitKeyNameTable();
	}

	bool IsKeyDown( const char *pszKeyName, bool &bIsDown ) override
	{
		(void)pszKeyName;
		bIsDown = false;
		return false;
	}

	const char *Key_NameForKey( EngineKey iKeyNum ) override
	{
		HostInitKeyNameTable();
		if( iKeyNum == K_MOUSE1 ) return "MOUSE1";
		if( iKeyNum == K_MOUSE2 ) return "MOUSE2";
		if( iKeyNum == K_MOUSE3 ) return "MOUSE3";
		if( iKeyNum == K_MOUSE4 ) return "MOUSE4";
		if( iKeyNum == K_MOUSE5 ) return "MOUSE5";
		if( iKeyNum == K_MWHEELUP ) return "MWHEELUP";
		if( iKeyNum == K_MWHEELDOWN ) return "MWHEELDOWN";
		if( iKeyNum >= 0 && iKeyNum < 256 )
			return s_hostKeyNames[iKeyNum];
		return "";
	}

	const char *Key_BindingForKey( EngineKey iKeyNum ) override
	{
		(void)iKeyNum;
		return "";
	}

	vgui2::KeyCode GetVGUI2KeyCodeForBind( const char *pszBind ) override
	{
		if( !pszBind || !*pszBind )
			return vgui2::KEY_NONE;
		EngineKey key = Key_KeyStringToKeyNum( pszBind );
		if( key <= 0 )
			return vgui2::KEY_NONE;
		return (vgui2::KeyCode)key;
	}

	void GetVideoModes( vmode_t **ppModes, int *piNumModes ) override
	{
		if( ppModes )
			*ppModes = &m_mode;
		if( piNumModes )
			*piNumModes = 1;
	}

	void GetCurrentVideoMode( int *piWidth, int *piHeight, int *piBPP ) override
	{
		if( g_host.width > 0 )
			m_width = g_host.width;
		if( g_host.height > 0 )
			m_height = g_host.height;
		m_mode.iWidth = m_width;
		m_mode.iHeight = m_height;
		m_mode.iBPP = 32;
		if( piWidth ) *piWidth = m_width;
		if( piHeight ) *piHeight = m_height;
		if( piBPP ) *piBPP = 32;
	}

	void GetCurrentRenderer( char *pszName, int iNameLen, int *piWindowed, int *piHDModels, int *piAddonsFolder, int *piVidLevel ) override
	{
		if( pszName && iNameLen > 0 )
			snprintf( pszName, ( size_t )iNameLen, "OpenGL" );
		if( piWindowed ) *piWindowed = 1;
		if( piHDModels ) *piHDModels = 0;
		if( piAddonsFolder ) *piAddonsFolder = 0;
		if( piVidLevel ) *piVidLevel = 0;
	}

	bool IsConnectedToVACSecureServer() override
	{
		return false;
	}

	EngineKey Key_KeyStringToKeyNum( const char *pszKeyName ) override
	{
		if( !pszKeyName || !*pszKeyName )
			return -1;
		HostInitKeyNameTable();

		if( !strcmp( pszKeyName, "MOUSE1" ) || !strcmp( pszKeyName, "MOUSE_LEFT" )) return K_MOUSE1;
		if( !strcmp( pszKeyName, "MOUSE2" ) || !strcmp( pszKeyName, "MOUSE_RIGHT" )) return K_MOUSE2;
		if( !strcmp( pszKeyName, "MOUSE3" ) || !strcmp( pszKeyName, "MOUSE_MIDDLE" )) return K_MOUSE3;
		if( !strcmp( pszKeyName, "MOUSE4" )) return K_MOUSE4;
		if( !strcmp( pszKeyName, "MOUSE5" )) return K_MOUSE5;
#ifdef K_MWHEELUP
		if( !strcmp( pszKeyName, "MWHEELUP" )) return K_MWHEELUP;
		if( !strcmp( pszKeyName, "MWHEELDOWN" )) return K_MWHEELDOWN;
#endif
		if( strlen( pszKeyName ) == 1 )
		{
			char c = pszKeyName[0];
			if( c >= 'A' && c <= 'Z' )
				c = c - 'A' + 'a';
			return ( unsigned char )c;
		}
		for( size_t i = 0; i < sizeof( kHostKeyNames ) / sizeof( kHostKeyNames[0] ); ++i )
		{
			if( !strcasecmp( kHostKeyNames[i].name, pszKeyName ))
				return kHostKeyNames[i].key;
		}
		return -1;
	}

private:
	int m_width, m_height;
	vmode_t m_mode;
};

/* ------------------------------------------------------------------ */
/* Singletons + factory                                                */
/* ------------------------------------------------------------------ */

static HostBaseUI *s_baseUI;
static HostEngineVGui *s_engineVGui;
static HostGameUIFuncs *s_gameUIFuncs;

IBaseUI *HostBaseUI_Create( void )
{
	if( !s_baseUI )
		s_baseUI = new HostBaseUI();
	return s_baseUI;
}

IEngineVGui *HostEngineVGui_Create( void )
{
	if( !s_engineVGui )
		s_engineVGui = new HostEngineVGui();
	return s_engineVGui;
}

IGameUIFuncs *HostGameUIFuncs_Create( void )
{
	if( !s_gameUIFuncs )
		s_gameUIFuncs = new HostGameUIFuncs();
	return s_gameUIFuncs;
}

void HostGameUIFuncs_SetEngfuncs( goldsrc::cl_enginefunc_t *engfuncs )
{
	(void)engfuncs;
}

void *HostSurface_GetSingleton( void );

IBaseInterface *HostCreateInterface( const char *name, int *returnCode )
{
	if( returnCode )
		*returnCode = 0;
	if( !name )
		return nullptr;

	if( !strcmp( name, "VGUI_Surface026" ))
	{
		void *s = HostSurface_GetSingleton();
		if( s && returnCode )
			*returnCode = 0;
		return static_cast<IBaseInterface *>( s );
	}
	if( !strcmp( name, "BaseUI001" ))
		return HostBaseUI_Create();
	if( !strcmp( name, "VEngineVGui001" ))
		return HostEngineVGui_Create();
	if( !strcmp( name, "VENGINE_GAMEUIFUNCS_VERSION001" ))
		return HostGameUIFuncs_Create();

	if( returnCode )
		*returnCode = 1;
	return nullptr;
}
