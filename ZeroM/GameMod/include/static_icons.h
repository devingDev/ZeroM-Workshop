#pragma once
#include "gamemod.h"

// Use only for 16x16 RGBA tables that remain immutable until module_stop.
// Transient buffers must use the original copying registration function.
using IconRegistration = int (*)(const uint16_t *, const uint8_t *, int);

static inline IconRegistration staticIconWriter(ZeroMData *z)
{
    if (z->apiVersion >= 9 && z->getService) {
        if (void *fn = z->getService("zerom.staticIcon.v1"))
            return reinterpret_cast<IconRegistration>(fn);
    }
    return z->registerItemIconEx;
}
