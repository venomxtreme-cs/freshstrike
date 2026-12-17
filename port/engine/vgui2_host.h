/*
 * vgui2_host.h - engine-side contract for the NextClient GameUI host library
 *
 * Drop into the engine (xash3d-fwgs fork), e.g. engine/client/vgui/vgui2_host.h.
 *
 * The engine owns this struct's layout; the support library fills it in InitAPI().
 * If you keep both sides in your repo (recommended), this is the only ABI you must
 * never break. If you instead reuse the shipped libvgui2_support.so, its InitAPI
 * writes a *different* layout (see docs/GAMEUI_IN_XASH.md, appendix A) - in that
 * case do not use this header, use the offsets listed there.
 */
#ifndef VGUI2_HOST_H
#define VGUI2_HOST_H

#ifdef __cplusplus
extern "C" {
#endif

typedef struct vgui2_host_api_s
{
	/* lifecycle: called by the engine */
	void	(*Startup)( const char *clientlib, int width, int height, void *engfuncs );
	void	(*Shutdown)( void );
	void	(*Paint)( void );
	void	*(*GetPanel)( void );

	/* GameUI front-end: pause menu / main menu visibility */
	void	(*ActivateGameUI)( void );
	void	(*HideGameUI)( void );
	int	(*IsGameUIActive)( void );

	/* input, forwarded only while GameUI is active */
	void	(*Mouse)( int action, int code );	/* VGUI_MouseAction, VGUI_MouseCode */
	void	(*Key)( int action, int code );		/* VGUI_KeyAction, VGUI_KeyCode */
	void	(*MouseMove)( int x, int y );
	void	(*TextInput)( const char *text );

	/* console + progress (optional, may be NULL) */
	void	(*ShowConsole)( void );
	void	(*HideConsole)( void );
	void	(*ClearConsole)( void );
	void	(*ConsolePrintf)( const char *fmt, ... );
	void	(*LoadingStarted)( const char *type, const char *name );
	void	(*LoadingFinished)( const char *type, const char *name );

	/* host state query (optional, may be NULL); 1 once GameUI is initialized */
	int	(*IsStarted)( void );
} vgui2_host_api_t;

/*
 * Load the support module, resolve InitAPI, fill the api struct and call Startup().
 * Returns 0 on success, negative on failure (already logged by the module).
 *
 *   moduleName  - "libvgui2_support.so" (or the path you installed it at)
 *   gamelibdir  - directory that holds libGameUI.so + its deps, exported to the
 *                 module as XASH3D_GAMELIBDIR (it will dlopen with RTLD_GLOBAL)
 *   clientlib   - path passed to the module as the "clientlib" argument (GameUI path)
 *   engfuncs    - pointer to the engine function table handed to GameUI007::Start()
 */
int VGui2_LoadHost( const char *moduleName, const char *gamelibdir,
	const char *clientlib, void *engfuncs, int width, int height );

void VGui2_UnloadHost( void );
const vgui2_host_api_t *VGui2_Host( void );
int  VGui2_IsLegacy( void );	/* 1 when the module only exports stock InitAPI */

/* convenience wrappers used by the engine */
int  VGui2_IsActive( void );
void VGui2_Frame( void );
int  VGui2_HandleKey( int down, int keynum, int unicode );
int  VGui2_HandleMouse( int down, int button, int x, int y );

#ifdef __cplusplus
}
#endif

#endif /* VGUI2_HOST_H */
