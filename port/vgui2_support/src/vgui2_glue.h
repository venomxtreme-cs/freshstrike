/*
 * vgui2_glue.h - minimal host glue contract
 */
#ifndef FRESHSTRIKE_VGUI2_GLUE_H
#define FRESHSTRIKE_VGUI2_GLUE_H

#include "host_runtime.h"

void HostStartupLibrary( const char *clientlib, int width, int height, void *engfuncs );
void HostSetDrawApi( int version, vgui_support_interface_t *out, const vgui_support_api_t *engfuncs );

#endif /* FRESHSTRIKE_VGUI2_GLUE_H */
