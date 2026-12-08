#include "bwt_transform.h"
#include "tstream.h"
#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

enum BWTTStreamState : uint8_t
{
  BWTSTREAM_STATE_HAVE_NOTHING_BUFFERED,
  BWT_STATE_HAVE_DATA_BUFFERED,
  BWT_STATE_HAVE_METADATA_BUFFERED
};

typedef struct
{
  enum BWTTStreamState state;
  size_t last_transform_index;
  TStream* source;
  struct BWTTStreamStateBuffer
  {
    uint8_t* ptr;
    size_t length;
    uint8_t* data_start;
    size_t data_count;
  } buffer;
} BWTTStreamState;

size_t
bwt_tstream_read(TStream* source, size_t length, uint8_t* destination);

bool
bwt_tstream_from_read_stream(TStream** stream,
                             TStream* source,
                             size_t length,
                             uint8_t buffer[length]);
