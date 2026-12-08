#include "mtf_tstream.h"
#include "debug.h"
#include "mtf_transform.h"
#include "tstream.h"
#include "tstream_private.h"
#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

bool
mtf_tstream_from_read_stream(TStream** stream_ptr,
                             TStream* source,
                             size_t length,
                             uint8_t buffer[length])
{
  assert(source->mode == TSTREAM_MODE_READ);
  TStream* stream = malloc(sizeof(*stream));
  if (!stream) {
    return true;
  }

  MTFTStreamState* state = malloc(sizeof(*state));
  if (!state) {
    free(stream);
    return true;
  }

  *state = (MTFTStreamState){
    .source = source,
    .state = MTFTSTREAM_STATE_HAVE_NOTHING_BUFFERED,
    .buffer =
      (struct BWTTStreamStateBuffer){
        .ptr = buffer,
        .data_start = buffer,
        .length = length,
        .data_count = 0,
      },
  };

  stream->mode = TSTREAM_MODE_READ;
  stream->type = TSTREAM_TYPE_IMPL;
  stream->impl_read_function = &mtf_tstream_read;
  stream->impl_state = state;

  debug_printf("New MTF TStream: %p\n", stream);

  *stream_ptr = stream;
  return false;
}

size_t
mtf_tstream_read(TStream* stream, size_t length, uint8_t* destination)
{
  MTFTStreamState* const state = stream->impl_state;
  TStream* const source = state->source;
  size_t supplied = 0;
  while (supplied < length) {
    if (state->state == MTFTSTREAM_STATE_HAVE_NOTHING_BUFFERED) {
      assert(state->buffer.data_count == 0); // ???
      const auto buffer = state->buffer.ptr;
      state->buffer.data_start = buffer;
      debug_printf("filling %lu buffer from source\n", state->buffer.length);
      const size_t read_count =
        tstream_read(source, state->buffer.length, buffer);

      debug_printf("read %lu bytes from source\n", read_count);

      if (!read_count)
        break; // had nothing, read nothing => nothing to do

      state->buffer.data_count = read_count;

      /* DEBUG */
      {
        debug_printf("mtf_transform(%lu, %p, %p)\n",
                     state->buffer.data_count,
                     state->buffer.data_start,
                     state->buffer.data_start);
        for (size_t i = 0; i < state->buffer.data_count; i++) {
          debug_printf_continue("%c ", state->buffer.data_start[i]);
        }
        debug_printf_continue("\n");
      }
      /* DEBUG END */
      mtf_transform(state->buffer.data_count,
                    state->buffer.data_start,
                    state->buffer.data_start);
      /* DEBUG */
      {
        for (size_t i = 0; i < state->buffer.data_count; i++) {
          debug_printf_continue("%c ", state->buffer.data_start[i]);
        }
        debug_printf_continue("\n");
      }
      /* DEBUG END */
      state->state = MTFTSTREAM_STATE_HAVE_DATA_BUFFERED;
    }

    {
      const size_t remaining = length - supplied;
      const size_t copy_count = remaining <= state->buffer.data_count
                                  ? remaining
                                  : state->buffer.data_count;
      memcpy(destination, state->buffer.data_start, copy_count);
      destination += copy_count;
      /* DEBUG */
      {
        debug_printf("Copied %lu bytes for caller\n", copy_count);
        for (size_t i = 0; i < copy_count; i++) {
          debug_printf_continue("%02x ", destination[i]);
        }
        debug_printf_continue("\n");
      }
      /* END DEBUG */
      state->buffer.data_start += copy_count;
      supplied += copy_count;
      state->buffer.data_count -= copy_count;
    }

    if (0 == state->buffer.data_count) {
      switch (state->state) {
        case MTFTSTREAM_STATE_HAVE_DATA_BUFFERED:
          state->state = MTFTSTREAM_STATE_HAVE_NOTHING_BUFFERED;
          break;
        case MTFTSTREAM_STATE_HAVE_NOTHING_BUFFERED:
          assert(false); // ???
          break;
      }
    }
  }

  return supplied;
}
