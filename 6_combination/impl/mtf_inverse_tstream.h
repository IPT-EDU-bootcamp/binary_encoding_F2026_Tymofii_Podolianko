#include "mtf_transform.h"
#include "tstream.h"
#include "tstream_private.h"
#include <stddef.h>
#include <stdint.h>

enum MTFTInverseStreamState : uint8_t
{
  MTFINVERSESTREAM_STATE_COLLECTING_DATA,
  MTFINVERSESTREAM_STATE_WRITE_BUFFERED_DATA,
};

typedef struct
{
  enum MTFTInverseStreamState state;
  TStream* destination;
  struct MTFTInverseStreamStateBuffer
  {
    uint8_t* ptr;
    size_t length;
  } buffer;
  struct MTFInverseTStreamAccept
  {
    uint8_t* ptr;
    size_t count;
  } accept;
  struct
  {
    uint8_t* ptr;
    size_t count;
  } write;
} MTFTInverseStreamState;

bool
mtf_inverse_tstream_from_write_stream(TStream** stream,
                                      TStream* destination,
                                      size_t length,
                                      uint8_t buffer[length]);

size_t
mtf_inverse_tstream_write(TStream* stream,
                          size_t length,
                          uint8_t source[length]);

void
mtf_inverse_tstream_close(TStream* stream);
