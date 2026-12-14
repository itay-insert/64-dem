#pragma once


#include "uint_definitions.h"
#include <stdbool.h>

#define R (1 << 0)
#define W (1 << 1)


typedef struct {
    u8 premissions;
    bool rw; // true = write, false = read;
} __attribute__((packed)) memory_watch_t;

