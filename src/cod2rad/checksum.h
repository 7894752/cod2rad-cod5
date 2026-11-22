/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#ifndef CHECKSUM_H
#define CHECKSUM_H

#include <stddef.h>

unsigned int Com_BlockChecksumKey32( void const *data, size_t length, unsigned int initialCrc );

static inline unsigned int Com_BlockChecksum32( void const *buffer, size_t length )
{
	return Com_BlockChecksumKey32( buffer, length, 0 );
}

#endif
