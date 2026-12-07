//
// Copyright(C) 1993-1996 Id Software, Inc.
// Copyright(C) 2005-2014 Simon Howard
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// DESCRIPTION:
//	WAD I/O functions.
//

#include <stdio.h>
#ifdef DOOMGENERIC_64DEM
#define malloc dem_alloc
#define free dem_free
#define realloc dem_realloc
#include "sys.h"
#undef malloc
#undef free
#undef realloc
#endif
#include "m_misc.h"
#include "w_file.h"
#include "z_zone.h"

typedef struct
{
    wad_file_t wad;
#ifdef DOOMGENERIC_64DEM
    int fd;
#else
    FILE *fstream;
#endif
} stdc_wad_file_t;

extern wad_file_class_t stdc_wad_file;

static wad_file_t *W_StdC_OpenFile(char *path)
{
    stdc_wad_file_t *result;
#ifdef DOOMGENERIC_64DEM
    int fd = fs_open(path, RD_ONLY, 0);
    if (fd < 0)
        return NULL;
    i64 size = fs_seek(fd, 0, SEEK_END);
    if (size < 0 || fs_seek(fd, 0, SEEK_SET) < 0) {
        fs_close(fd);
        return NULL;
    }
#else
    FILE *fstream = fopen(path, "rb");
    if (!fstream)
        return NULL;
#endif

    // Create a new stdc_wad_file_t to hold the file handle.

    result = Z_Malloc(sizeof(stdc_wad_file_t), PU_STATIC, 0);
    result->wad.file_class = &stdc_wad_file;
    result->wad.mapped = NULL;
#ifdef DOOMGENERIC_64DEM
    result->wad.length = (unsigned int)size;
    result->fd = fd;
#else
    result->wad.length = M_FileLength(fstream);
    result->fstream = fstream;
#endif

    return &result->wad;
}

static void W_StdC_CloseFile(wad_file_t *wad)
{
    stdc_wad_file_t *stdc_wad;

    stdc_wad = (stdc_wad_file_t *) wad;

#ifdef DOOMGENERIC_64DEM
    fs_close(stdc_wad->fd);
#else
    fclose(stdc_wad->fstream);
#endif
    Z_Free(stdc_wad);
}

// Read data from the specified position in the file into the 
// provided buffer.  Returns the number of bytes read.

size_t W_StdC_Read(wad_file_t *wad, unsigned int offset,
                   void *buffer, size_t buffer_len)
{
    stdc_wad_file_t *stdc_wad;
    stdc_wad = (stdc_wad_file_t *) wad;

#ifdef DOOMGENERIC_64DEM
    if (fs_seek(stdc_wad->fd, offset, SEEK_SET) < 0)
        return 0;
    i64 result = fs_read(stdc_wad->fd, buffer, buffer_len);
    return result < 0 ? 0 : (size_t)result;
#else
    if (fseek(stdc_wad->fstream, offset, SEEK_SET) != 0)
        return 0;
    return fread(buffer, 1, buffer_len, stdc_wad->fstream);
#endif
}


wad_file_class_t stdc_wad_file = 
{
    W_StdC_OpenFile,
    W_StdC_CloseFile,
    W_StdC_Read,
};


