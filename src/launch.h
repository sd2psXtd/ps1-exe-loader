#pragma once
#include "psx_exe.h"
typedef void (*psx_launch_status_t)(void *context, const char *message);
int psx_launch(mcfs_t *fs, const char *path, unsigned slot,
               psx_launch_status_t status, void *context);
