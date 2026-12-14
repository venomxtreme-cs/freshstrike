/*
 * vgui2_startup.cpp - NextClient GameUI host for Xash3D (Android)
 *
 * Reconstructed from libvgui2_support.so (Xash3D FWGS 0.21-a4d4155):
 *   VGui2_Startup(const char*, vgui_support::CEngineSurface*, void*) @ 0x688a8
 *   InitAPI(vgui2_host_api_t*)                                      @ 0x6de20
 *
 * Verified facts used here (arm64 disassembly):
 *   - GameUI007 vtable: ActivateGameUI = slot 5 (+0x28),
 *                       HideGameUI     = slot 11 (+0x58),
 *                       IsGameUIActive = slot 12 (+0x60)
 *   - input goes through libvgui2's singletons:
 *       vgui2::surface() (mangled _ZN5vgui27surfaceEv), vtable +0x2a0 on key
 *       vgui2::input()   (mangled _ZN5vgui25inputEv),   vtable +0x28 on key
 *     plus vgui::XashKey/XashMouseMove/XashTextInput for scancode mapping
 *   - preload list: tier0, vstdlib, vgui2, steam_api (RTLD_GLOBAL)
 *   - filesystem: libfilesystem_stdio.so -> CreateInterface("VFileSystem009")
 *
 * Everything engine-specific is in ../engine/vgui2_host.h (the contract).
 */

#include <dlfcn.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../engine/vgui2_host.h"

typedef void *(*CreateInterfaceFn)(const char *, int *);
typedef void (*SetLanguageFn)(const char *);

/* --------------------------------------------------------------------- */
/* logging                                                               */
/* --------------------------------------------------------------------- */

static FILE *g_log;

static void NkLogOpen(void)
{
	if (g_log)
		return;

	const char *basedir = getenv("XASH3D_BASEDIR");
	char path[1024];

	if (basedir && *basedir)
		snprintf(path, sizeof(path), "%s/nextclient_gameui.log", basedir);
	else
		snprintf(path, sizeof(path), "/sdcard/xash/nextclient_gameui.log");

	g_log = fopen(path, "a");
	if (!g_log)
	{
		snprintf(path, sizeof(path), "/sdcard/xash/nextclient_gameui.log");
		g_log = fopen(path, "a");
	}
}

static void NkLog(const char *fmt, ...)
{
	if (!g_log)
		return;

	va_list ap;
	va_start(ap, fmt);
	vfprintf(g_log, fmt, ap);
	va_end(ap);
	fputc('\n', g_log);
	fflush(g_log);
}

/* --------------------------------------------------------------------- */
/* modules                                                               */
/* --------------------------------------------------------------------- */

static void *g_fsModule;
static void *g_vgui2Module;
static void *g_gameUIModule;
static void *g_steamModule;
static CreateInterfaceFn g_gameUIFactory;
static void *g_gameUI;              /* GameUI007 object */
static SetLanguageFn g_setLanguage; /* vgui2::ISurface::SetLanguage, if used */

static void *NkLoadFromGameDir(const char *name)
{
	const char *dir = getenv("XASH3D_GAMELIBDIR");
	char path[1024];

	if (dir && *dir)
	{
		snprintf(path, sizeof(path), "%s/%s", dir, name);
		NkLog("Sys_LoadModule: tentando \"%s\" via XASH3D_GAMELIBDIR", path);

		void *h = dlopen(path, RTLD_NOW | RTLD_GLOBAL);
		if (h)
			return h;

		NkLog("Sys_LoadModule: falhou \"%s\": %s", path, dlerror());
	}

	return dlopen(name, RTLD_NOW | RTLD_GLOBAL);
}

static void NkPreload(const char *soname)
{
	const char *dir = getenv("XASH3D_GAMELIBDIR");
	if (!dir || !*dir)
	{
		NkLog("VGui2_Startup: XASH3D_GAMELIBDIR nao definida, nao deu pra pre-carregar as "
		      "dependencias do GameUI.so");
		return;
	}

	char path[1024];
	snprintf(path, sizeof(path), "%s/%s", dir, soname);

	if (dlopen(path, RTLD_NOW | RTLD_GLOBAL))
		NkLog("VGui2_Startup: pre-carregou \"%s\" (RTLD_GLOBAL)", path);
	else
		NkLog("VGui2_Startup: pre-carga de \"%s\" falhou: %s", path, dlerror());
}

/* --------------------------------------------------------------------- */
/* GameUI calls (vtable slots verified from the binary)                  */
/* --------------------------------------------------------------------- */

typedef void (*VoidFn)(void *);
typedef int (*BoolFn)(void *);

static void CallGameUI(void *obj, size_t slot)
{
	if (!obj)
		return;

	void **vtbl = *(void ***)obj;
	VoidFn fn = (VoidFn)vtbl[slot / sizeof(void *)];
	if (fn)
		fn(obj);
}

static int CallGameUIBool(void *obj, size_t slot)
{
	if (!obj)
		return 0;

	void **vtbl = *(void ***)obj;
	BoolFn fn = (BoolFn)vtbl[slot / sizeof(void *)];
	return fn ? fn(obj) : 0;
}

static void GameUIActivate(void) { CallGameUI(g_gameUI, 0x28); }
static void GameUIHide(void)     { CallGameUI(g_gameUI, 0x58); }
static int  IsGameUIActive(void) { return CallGameUIBool(g_gameUI, 0x60); }

/* --------------------------------------------------------------------- */
/* Steam handshake                                                       */
/* --------------------------------------------------------------------- */

static void NkTrySteamApiInit(void)
{
	NkLog("NkTrySteamApiInit: antes de Sys_LoadModule(steam_api)");
	g_steamModule = NkLoadFromGameDir("libsteam_api.so");

	if (!g_steamModule)
	{
		NkLog("VGui2_Startup: steam_api nao carregada, SteamAPI_Init pulado");
		return;
	}

	void *initSym = dlsym(g_steamModule, "SteamAPI_Init");
	if (!initSym)
	{
		NkLog("VGui2_Startup: SteamAPI_Init nao exportada por steam_api");
		return;
	}

	NkLog("NkTrySteamApiInit: antes de chamar initFn() -- se travar aqui, o problema esta "
	      "DENTRO de SteamAPI_Init()/Initialize()");

	int ok = ((int (*)(void))initSym)();
	if (ok)
		NkLog("VGui2_Startup: SteamAPI_Init() ok");
	else
		NkLog("VGui2_Startup: SteamAPI_Init() devolveu false (Steam fechada, deslogada, "
		      "ou steam_appid.txt sem o jogo dessa conta)");
}

/* --------------------------------------------------------------------- */
/* startup sequence                                                      */
/* --------------------------------------------------------------------- */

static void NkStartup(const char *clientlib, int width, int height, void *engfuncs)
{
	(void)width;
	(void)height;

	NkLogOpen();
	NkLog("VGui2_Startup: clientlib = %s", clientlib ? clientlib : "(null)");

	/* 1. filesystem factory */
	g_fsModule = NkLoadFromGameDir("libfilesystem_stdio.so");
	if (!g_fsModule)
	{
		NkLog("VGui2_Startup: Sys_LoadModule(filesystem_stdio) falhou");
		return;
	}

	CreateInterfaceFn fsFactory = (CreateInterfaceFn)dlsym(g_fsModule, "CreateInterface");
	if (!fsFactory)
	{
		NkLog("VGui2_Startup: Sys_GetFactory(filesystem_stdio) falhou (sem CreateInterface?)");
		return;
	}

	if (!fsFactory("VFileSystem009", NULL))
		NkLog("VGui2_Startup: factory nao resolveu FILESYSTEM_INTERFACE_VERSION (VFileSystem009)");

	/* 2. preload deps so cross-APK DT_NEEDED resolves */
	NkPreload("libtier0.so");
	NkPreload("libvstdlib.so");
	NkPreload("libvgui2.so");
	NkPreload("libsteam_api.so");

	g_vgui2Module = NkLoadFromGameDir("libvgui2.so");

	/* 3. GameUI itself */
	g_gameUIModule = NkLoadFromGameDir("libGameUI.so");
	if (!g_gameUIModule)
	{
		NkLog("VGui2_Startup: Sys_LoadModule(GameUI) falhou");
		return;
	}

	/* 4. Steam */
	NkTrySteamApiInit();

	/* 5. factories + interface */
	g_gameUIFactory = (CreateInterfaceFn)dlsym(g_gameUIModule, "CreateInterface");
	if (!g_gameUIFactory)
	{
		NkLog("VGui2_Startup: um dos factories (this/GameUI) veio nulo");
		return;
	}

	g_gameUI = g_gameUIFactory("GameUI007", NULL);
	if (!g_gameUI)
	{
		NkLog("VGui2_Startup: factory nao resolveu GameUI007");
		return;
	}

	/* 6. BaseUI::Initialize(factories, 3) and BaseUI::Start(engfuncs, 0, ...)
	 * In this implementation BaseUI == this module: we call GameUI directly in
	 * the same order the shipped host does. See the shipped wrapper for the
	 * exact argument list (disasm/libvgui2_support_arm64.vgui_support_VGui_Startup.asm). */
	CreateInterfaceFn factories[3] = { g_gameUIFactory, fsFactory, NULL };

	typedef void (*InitializeFn)(void *obj, CreateInterfaceFn *, int);
	typedef void (*StartFn)(void *obj, void *, int, void *);

	void **vtbl = *(void ***)g_gameUI;

	NkLog("VGui2_Startup: chegou ate Initialize/Start");
	((InitializeFn)vtbl[2])(g_gameUI, factories, 3);   /* slot 2: Initialize */
	((StartFn)vtbl[6])(g_gameUI, engfuncs, 0, NULL);   /* slot 6: Start */

	if (g_setLanguage)
		g_setLanguage("english");
}

/* --------------------------------------------------------------------- */
/* exported: InitAPI + VGui2_*                                           */
/* --------------------------------------------------------------------- */

extern "C" void InitAPI(vgui2_host_api_t *api)
{
	NkLogOpen();

	if (!api)
	{
		NkLog("VGui2_Startup: InitAPI recebeu api nulo");
		return;
	}

	memset(api, 0, sizeof(*api));

	api->Startup = NkStartup;
	api->Shutdown = NULL;      /* TODO: GameUI Shutdown + SteamAPI_Shutdown */
	api->Paint = NULL;         /* TODO: vgui2::surface()->Paint? + input()->RunFrame */
	api->GetPanel = NULL;
	api->ActivateGameUI = GameUIActivate;
	api->HideGameUI = GameUIHide;
	api->IsGameUIActive = IsGameUIActive;

	/* input: forward into libvgui2 singletons
	 *   vgui2::input()  -> vtable +0x28 (key)
	 *   vgui2::surface()->... -> vtable +0x2a0 before the key is dispatched
	 * Implement once the vgui2 build for Android is in place; wrong slots crash. */
	api->Mouse = NULL;
	api->Key = NULL;
	api->MouseMove = NULL;
	api->TextInput = NULL;
}

extern "C" void VGui2_GameUIActivate(void) { GameUIActivate(); }
extern "C" void VGui2_GameUIHide(void)     { GameUIHide(); }
extern "C" int  VGui2_IsGameUIActive(void) { return IsGameUIActive(); }
