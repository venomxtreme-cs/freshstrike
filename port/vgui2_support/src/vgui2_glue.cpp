#include "vgui2_glue.h"
#include "vgui2_log.h"

VGui2Interfaces g_vgui2;
bool g_vgui2Ready;

/* Each entry: display name, primary interface string, fallback string.
 * The fallback exists because the NextClient build registers a "Next" flavour of
 * surface/scheme (VGUI_SurfaceNext001 is the string found inside libGameUI.so). */
struct InterfaceRequest
{
	const char *label;
	const char *version;
	const char *fallback;
	void **slot;
};

static void *TryFactories( VGui2CreateInterfaceFn *factories, int count, const char *version )
{
	for( int i = 0; i < count; i++ )
	{
		if( !factories[i] )
			continue;

		void *iface = factories[i]( version, NULL );
		if( iface )
			return iface;
	}
	return NULL;
}

int VGui2GlueInit( VGui2CreateInterfaceFn *factories, int count, const char *appName )
{
	InterfaceRequest requests[] = {
		{ "KeyValues",       "KeyValues003",           NULL,                    &g_vgui2.keyValues     },
		{ "ivgui",           "VGUI_ivgui006",          NULL,                    &g_vgui2.ivgui         },
		{ "Localize",        "VGUI_Localize003",       NULL,                    &g_vgui2.localize      },
		{ "FileSystem",      "VFileSystem009",         NULL,                    &g_vgui2.filesystem    },
		{ "Panel",           "VGUI_Panel007",          NULL,                    &g_vgui2.panel         },
		{ "Surface",         "VGUI_Surface026",        "VGUI_SurfaceNext001",   &g_vgui2.surface       },
		{ "Scheme",          "VGUI_Scheme009",         "VGUI_SchemeNext001",    &g_vgui2.scheme        },
		{ "System",          "VGUI_System009",         NULL,                    &g_vgui2.system        },
		{ "Input",           "VGUI_Input004",          NULL,                    &g_vgui2.input         },
		{ "InputInternal",   "VGUI_InputInternal001",  NULL,                    &g_vgui2.inputInternal },
	};

	const int total = (int)( sizeof( requests ) / sizeof( requests[0] ) );
	int resolved = 0;

	NkLog( "InitializeVGui2Interfaces: app=\"%s\", %d factories", appName ? appName : "(null)", count );

	for( int i = 0; i < total; i++ )
	{
		InterfaceRequest &r = requests[i];
		void *iface = TryFactories( factories, count, r.version );

		if( !iface && r.fallback )
			iface = TryFactories( factories, count, r.fallback );

		*r.slot = iface;

		if( iface )
		{
			resolved++;
			NkLog( "InitializeVGui2Interfaces: %s = %s (%p)", r.label, r.version, iface );
		}
		else
		{
			NkLog( "InitializeVGui2Interfaces: %s = %s FALHOU", r.label, r.version );
		}
	}

	/* locale is part of the reference startup: setlocale(LC_*, "") for
	 * LC_ALL/LC_CTYPE/LC_MONETARY/LC_NUMERIC. Kept here so the order matches. */
	if( resolved == total )
		g_vgui2Ready = true;

	NkLog( "InitializeVGui2Interfaces: %d/%d interfaces", resolved, total );
	return resolved;
}

void VGui2GlueShutdown( void )
{
	if( !g_vgui2Ready )
		return;

	/* Reference order (VGui2_Shutdown @ 0x698b8): ivgui->Shutdown() first, then
	 * the module is unloaded by the loader (Sys_UnloadModule). */
	if( g_vgui2.ivgui )
		IVGui::Shutdown( g_vgui2.ivgui );

	g_vgui2 = VGui2Interfaces();
	g_vgui2Ready = false;
}

void VGui2GluePaint( void )
{
	if( !g_vgui2Ready || !g_vgui2.surface )
		return;

	int w = 0, h = 0;
	ISurface::GetScreenSize( g_vgui2.surface, w, h );

	/* Reference: App::paint(0,0,w,h) at App vtable +0x38, which runs the app's
	 * frame and paints the panel tree. Equivalent here until vgui::App exists. */
	ISurface::RunFrame( g_vgui2.surface );

	if( g_vgui2.ivgui )
		IVGui::RunFrame( g_vgui2.ivgui );

	VPANEL embedded = ISurface::GetEmbeddedPanel( g_vgui2.surface );
	if( g_vgui2.panel && embedded )
		IPanel::PaintTraverse( g_vgui2.panel, embedded, true, true );
}
