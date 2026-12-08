#ifndef TSTREAM_H
#define TSTREAM_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

typedef struct TStream TStream;
enum TStreamMode : uint8_t
{
  TSTREAM_MODE_READ,
  TSTREAM_MODE_WRITE
};

bool
tstream_open(TStream** tstream_ptr, const char path[], enum TStreamMode mode);

bool
tstream_from_file(TStream** tstream_ptr, FILE* file, enum TStreamMode mode);

bool
tstream_close(TStream* tstream);

size_t
tstream_read(TStream* tstream, size_t length, uint8_t destination[length]);

size_t
tstream_write(TStream* tstream, size_t length, uint8_t source[length]);
#endif
