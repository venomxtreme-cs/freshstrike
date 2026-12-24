#ifndef FRESHSTRIKE_GAMEUI10210_DIRECT_H
#define FRESHSTRIKE_GAMEUI10210_DIRECT_H

#include <sys/stat.h>
#include <sys/types.h>

static inline int _mkdir(const char *path)
{
    return mkdir(path, 0777);
}

#endif
