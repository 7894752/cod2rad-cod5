/* zutil.c -- target dependent utility functions for the compression library
 * Copyright (C) 1995-2002 Jean-loup Gailly.
 * For conditions of distribution and use, see copyright notice in zlib.h 
 */

#include <stdlib.h>
#include "com_memory.h"
extern "C" void *z_1_1_4_zcalloc(void *opaque,unsigned int items,unsigned int size) {
    if(opaque) items+=size-size;
    return Z_MallocInternal(items*size);
}
extern "C" void z_1_1_4_zcfree(void *opaque,void *ptr) {
    Z_FreeInternal(ptr);
    if(opaque) return;
}

