/* zutil.c -- target dependent utility functions for the compression library
 * Copyright (C) 1995-2002 Jean-loup Gailly.
 * For conditions of distribution and use, see copyright notice in zlib.h 
 */

extern "C" {
const char *z_errmsg[10] = {"need dictionary","stream end","","file error","stream error","data error","insufficient memory","buffer error","incompatible version",""};
}

extern "C" const char *z_1_1_4_zlibVersion(void)
{
    return "1.1.4";
}

extern "C" const char *z_1_1_4_zError(int err)
{
    return z_errmsg[2 - err];
}
