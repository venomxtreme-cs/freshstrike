/*
config_save.h - config autosave notification

NextClient overlay delta (docs/ENGINE_PATCHES.md): shared prototype for the
deferred config save timer implemented in engine/common/host.c.
*/

#ifndef CONFIG_SAVE_H
#define CONFIG_SAVE_H

void Host_ConfigChanged( void );

#endif // CONFIG_SAVE_H
