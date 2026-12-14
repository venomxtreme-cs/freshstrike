/*
 * vgui2_glue.h - interface resolution, painting and shutdown for the host
 *
 * Mirrors vgui2::InitializeVGui2Interfaces(), vgui2::VGui_Paint() and
 * vgui2::VGui_Shutdown() from the reference libvgui2_support.so.
 *
 * One important architecture note, because it explains why this file is small:
 * each module that links VGUI2 statically carries its own copy of the panel layer
 * and its own interface globals. libGameUI.so resolves its own interfaces from the
 * factory list it receives in Initialize(factories, count) - it imports no vgui2
 * symbols at all (0 undefined vgui2:: symbols) and instead has the strings
 * KeyValues003 / VGUI_Panel007 / VGUI_ivgui006 / VGUI_InputInternal001 /
 * VGUI_System009 / VGUI_Localize003 / VGUI_SurfaceNext001 in its own rodata.
 *
 * So the globals below only serve *host* code (paint + input). GameUI does not
 * read them and never will.
 */

#ifndef FRESHSTRIKE_VGUI2_GLUE_H
#define FRESHSTRIKE_VGUI2_GLUE_H

#include "vgui2_api.h"

typedef void *(*VGui2CreateInterfaceFn)( const char *name, int *returnCode );

struct VGui2Interfaces
{
	void *keyValues;     /* KeyValues003      */
	void *ivgui;         /* VGUI_ivgui006     */
	void *localize;      /* VGUI_Localize003  */
	void *filesystem;    /* VFileSystem009    */
	void *panel;         /* VGUI_Panel007     */
	void *surface;       /* VGUI_Surface026 / VGUI_SurfaceNext001 */
	void *scheme;        /* VGUI_Scheme009 / VGUI_SchemeNext001   */
	void *system;        /* VGUI_System009    */
	void *input;         /* VGUI_Input004     */
	void *inputInternal; /* VGUI_InputInternal001 */
};

extern VGui2Interfaces g_vgui2;
extern bool g_vgui2Ready; /* the reference's "app initialized" flag @ d3000+0xa98 */

/* Tries every factory for every interface, like the reference loop. Returns the
 * number of interfaces that resolved (10 is a full set). */
int  VGui2GlueInit( VGui2CreateInterfaceFn *factories, int count, const char *appName );
void VGui2GlueShutdown( void );

/* The reference VGui2_Paint(): surface->GetScreenSize(&w,&h), then
 * App::paint(0, 0, w, h) at App vtable +0x38. Until the vendored vgui::App
 * (3rdparty/vgui2_support_vgui2-dev/src/Panel.cpp) is compiled here, this does
 * the equivalent: surface->RunFrame() + ipanel->PaintTraverse(embedded,...). */
void VGui2GluePaint( void );

#endif /* FRESHSTRIKE_VGUI2_GLUE_H */
