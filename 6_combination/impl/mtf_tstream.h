#include "tstream.h"
#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

enum MTFTStreamState : uint8_t
{
  MTFTSTREAM_STATE_HAVE_NOTHING_BUFFERED,
  MTFTSTREAM_STATE_HAVE_DATA_BUFFERED,
};

typedef struct
{
  enum MTFTStreamState state;
  TStream* source;
  struct BWTTStreamStateBuffer
  {
    uint8_t* ptr;
    size_t length;
    uint8_t* data_start;
    size_t data_count;
  } buffer;
} MTFTStreamState;

size_t
mtf_tstream_read(TStream* stream, size_t length, uint8_t* destination);

bool
mtf_tstream_from_read_stream(TStream** stream,
                             TStream* source,
                             size_t length,
                             uint8_t buffer[length]);
