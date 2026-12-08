#include "bwt_tstream.h"
#include "bwt_transform.h"
#include "debug.h"
#include "tstream.h"
#include "tstream_private.h"
#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

bool
bwt_tstream_from_read_stream(TStream** stream_ptr,
                             TStream* source,
                             size_t length,
                             uint8_t buffer[length])
{
  assert(source->mode == TSTREAM_MODE_READ);
  TStream* stream = malloc(sizeof(*stream));
  if (!stream) {
    return true;
  }

  BWTTStreamState* bwt_stream_state = malloc(sizeof(*bwt_stream_state));
  if (!bwt_stream_state) {
    free(stream);
    return true;
  }

  *bwt_stream_state = (BWTTStreamState){
    .source = source,
    .state = BWTSTREAM_STATE_HAVE_NOTHING_BUFFERED,
    .buffer =
      (struct BWTTStreamStateBuffer){
        .ptr = buffer,
        .data_start = buffer,
        .length = length,
        .data_count = 0,
      },
    .ready =
      (struct BWTTStreamReadyData){
        .ptr = nullptr,
        .count = 0,
      },
  };

  stream->mode = TSTREAM_MODE_READ;
  stream->type = TSTREAM_TYPE_IMPL;
  stream->impl_read_function = &bwt_tstream_read;
  stream->impl_state = bwt_stream_state;

  debug_printf("New BWT TStream: %p\n", stream);

  *stream_ptr = stream;
  return false;
}

static inline void
bwt_buffer_transform_fresh(BWTTStreamState* state)
{
  assert(state->buffer.data_count == 0); // ???
  const auto buffer = state->buffer.ptr;
  state->buffer.data_start = buffer;
  debug_printf("filling %lu buffer from source\n", state->buffer.length);
  const size_t read_count =
    tstream_read(state->source, state->buffer.length, buffer);

  debug_printf("read %lu bytes from source\n", read_count);

  if (!read_count)
    return; // had nothing, read nothing => nothing to do

  state->buffer.data_count = read_count;

  /* DEBUG */
  {
    debug_printf("bwt_transform(%lu, %p, %p)\n",
                 state->buffer.data_count,
                 state->buffer.data_start,
                 state->buffer.data_start);
    for (size_t i = 0; i < state->buffer.data_count; i++) {
      debug_printf_continue("%c ", state->buffer.data_start[i]);
    }
    debug_printf_continue("\n");
  }
  /* DEBUG END */
  state->last_transform_index = bwt_transform(state->buffer.data_count,
                                              state->buffer.data_start,
                                              state->buffer.data_start);
}

static inline void
bwt_switch_to_emit_metadate(TStream* stream)
{
  BWTTStreamState* const state = stream->impl_state;
  state->ready.ptr = (void*)&state->last_transform_index;
  state->ready.count = sizeof(state->last_transform_index);
  state->state = BWTSTREAM_STATE_HAVE_METADATA_BUFFERED;
  debug_printf(
    "%lu ready metadata at %p\n", state->ready.count, state->ready.ptr);
}

static inline void
bwt_switch_to_emit_buffered_data(BWTTStreamState* const state)
{
  state->ready.ptr = (void*)state->buffer.data_start;
  state->ready.count = state->buffer.data_count;
  state->state = BWTSTREAM_STATE_HAVE_DATA_BUFFERED;
  debug_printf("%lu ready data at %p\n", state->ready.count, state->ready.ptr);
}

static inline void
bwt_switch_to_have_nothing(BWTTStreamState* state)
{
  assert(state->ready.count == 0);
  state->buffer.data_count = 0;
  state->state = BWTSTREAM_STATE_HAVE_NOTHING_BUFFERED;
  debug_printf("No ready data anymore\n");
}

size_t
bwt_tstream_read(TStream* stream, size_t length, uint8_t* destination)
{
  BWTTStreamState* const state = stream->impl_state;
  size_t supplied = 0;

  while (supplied < length) {
    if (state->state == BWTSTREAM_STATE_HAVE_NOTHING_BUFFERED) {
      bwt_buffer_transform_fresh(state);
      if (!state->buffer.data_count) {
        debug_printf("Buffered nothing\n");
        break;
      }
      /* DEBUG */
      {
        debug_printf("buffer.data_start:\n");
        for (size_t i = 0; i < state->buffer.data_count; i++) {
          debug_printf_continue("%c ", state->buffer.data_start[i]);
        }
        debug_printf_continue("\n");
      }
      /* DEBUG END */
      bwt_switch_to_emit_metadate(stream);
    }

    {
      const size_t remaining = length - supplied;
      const size_t copy_count =
        remaining <= state->ready.count ? remaining : state->ready.count;
      memcpy(destination, state->ready.ptr, copy_count);
      state->ready.ptr += copy_count;
      supplied += copy_count;
      state->ready.count -= copy_count;
      /* DEBUG */
      {
        debug_printf("Copied %lu bytes for caller: \n", copy_count);
        for (size_t i = 0; i < copy_count; i++) {
          debug_printf_continue("%02x ", destination[i]);
        }
        debug_printf_continue("\n");
      }
      /* END DEBUG */
      destination += copy_count;
    }

    if (0 == state->ready.count) {
      switch (state->state) {
        case BWTSTREAM_STATE_HAVE_METADATA_BUFFERED:
          bwt_switch_to_emit_buffered_data(state);
          break;
        case BWTSTREAM_STATE_HAVE_DATA_BUFFERED:
          bwt_switch_to_have_nothing(state);
          break;
        case BWTSTREAM_STATE_HAVE_NOTHING_BUFFERED:
          assert(false); // ???
          break;
      }
    }
  }

  return supplied;
}
