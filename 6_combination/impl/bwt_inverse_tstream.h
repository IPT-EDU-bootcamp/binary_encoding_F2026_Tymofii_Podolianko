#include "bwt_transform.h"
#include "tstream.h"
#include "tstream_private.h"
#include <stddef.h>
#include <stdint.h>

enum BWTTInverseStreamState : uint8_t
{
  BWTINVERSESTREAM_STATE_COLLECTING_DATA,
  BWTINVERSESTREAM_STATE_COLLECTING_METADATA,
  BWTINVERSESTREAM_STATE_WRITE_BUFFERED_DATA,
};

typedef struct
{
  enum BWTTInverseStreamState state;
  size_t transform_index;
  TStream* destination;
  struct BWTTInverseStreamStateBuffer
  {
    uint8_t* ptr;
    size_t length;
  } buffer;
  struct BWTInverseTStreamAccept
  {
    uint8_t* ptr;
    size_t count;
  } accept;
  struct
  {
    uint8_t* ptr;
    size_t count;
  } write;
} BWTTInverseStreamState;

bool
bwt_inverse_tstream_from_write_stream(TStream** stream,
                                      TStream* destination,
                                      size_t length,
                                      uint8_t buffer[length]);

size_t
bwt_inverse_tstream_write(TStream* stream,
                          size_t length,
                          uint8_t source[length]);

void
bwt_inverse_tstream_close(TStream* stream);