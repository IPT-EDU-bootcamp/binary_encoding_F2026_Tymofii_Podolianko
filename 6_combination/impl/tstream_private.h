#ifndef TSTREAM_PRIVATE_H
#define TSTREAM_PRIVATE_H

#include "tstream.h"
#include <stdint.h>
#include <stdio.h>

enum TStreamType : uint8_t
{
  TSTREAM_TYPE_FILE,
  TSTREAM_TYPE_IMPL,
};

typedef struct TStream
{
  enum TStreamMode mode;
  enum TStreamType type;
  union
  {
    FILE* file;
    struct
    {
      void* impl_state;
      union
      {
        size_t (*impl_read_function)(TStream* stream,
                                     size_t length,
                                     uint8_t destination[length]);
        size_t (*impl_write_function)(TStream* stream,
                                      size_t length,
                                      uint8_t source[length]);
      };
      void (*impl_close_function)(TStream* stream);
    };
  };
} TStream;

#endif
