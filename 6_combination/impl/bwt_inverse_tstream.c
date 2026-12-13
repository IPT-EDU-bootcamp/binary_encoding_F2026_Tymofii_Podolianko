#include "bwt_inverse_tstream.h"
#include "bwt_transform.h"
#include "debug.h"
#include "tstream.h"
#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

bool
bwt_inverse_tstream_from_write_stream(TStream** stream_ptr,
                                      TStream* destination,
                                      size_t length,
                                      uint8_t buffer[length])
{
  assert(destination->mode == TSTREAM_MODE_WRITE);
  TStream* const stream = malloc(sizeof(*stream));
  if (!stream) {
    return true;
  }

  BWTTInverseStreamState* const state = malloc(sizeof(*state));
  if (!state) {
    free(stream);
    return true;
  }

  *state = (BWTTInverseStreamState){
    .state = BWTINVERSESTREAM_STATE_COLLECTING_METADATA,
    .destination = destination,
    .buffer =
      (struct BWTTInverseStreamStateBuffer){
        .ptr = buffer,
        .length = length,
      },
    .accept =
      (struct BWTInverseTStreamAccept){
        .ptr = (void*)&state->transform_index,
        .count = sizeof(state->transform_index),
      },
  };

  stream->mode = TSTREAM_MODE_WRITE;
  stream->type = TSTREAM_TYPE_IMPL;
  stream->impl_read_function = &bwt_inverse_tstream_write;
  stream->impl_close_function = &bwt_inverse_tstream_close;
  stream->impl_state = state;

  debug_printf("New BWT Inverse TStream: %p\n", stream);

  *stream_ptr = stream;
  return false;
}

size_t
bwt_inverse_tstream_write(TStream* stream,
                          size_t length,
                          uint8_t source[length])
{
  BWTTInverseStreamState* const state = stream->impl_state;
  size_t accounted_for = 0;

  debug_printf("length = %lu source = %p\n", length, source);

  while (accounted_for < length) {
    const size_t count_to_push = length - accounted_for;
    debug_printf("count_to_push = %lu\n", count_to_push);

    switch (state->state) {
      case BWTINVERSESTREAM_STATE_COLLECTING_METADATA: {
        const size_t copy_from_source_count =
          count_to_push <= state->accept.count ? count_to_push
                                               : state->accept.count;
        memcpy(state->accept.ptr, source, copy_from_source_count);
        state->accept.ptr += copy_from_source_count;
        state->accept.count -= copy_from_source_count;
        if (!state->accept.count) {
          state->accept.ptr = state->buffer.ptr;
          state->accept.count = state->buffer.length;
          state->state = BWTINVERSESTREAM_STATE_COLLECTING_DATA;
        }
        accounted_for += copy_from_source_count;
        source += copy_from_source_count;
      } break;

      case BWTINVERSESTREAM_STATE_COLLECTING_DATA: {
        const size_t copy_from_source_count =
          count_to_push <= state->accept.count ? count_to_push
                                               : state->accept.count;
        memcpy(state->accept.ptr, source, copy_from_source_count);
        state->accept.ptr += copy_from_source_count;
        state->accept.count -= copy_from_source_count;
        accounted_for += copy_from_source_count;
        source += copy_from_source_count;
        if (!state->accept.count) {
          bwt_transform_inverse(state->buffer.length,
                                state->buffer.ptr,
                                state->buffer.ptr,
                                state->transform_index);
          state->write.ptr = state->buffer.ptr;
          state->write.count = state->buffer.length;
          state->state = BWTINVERSESTREAM_STATE_WRITE_BUFFERED_DATA;
        } else {
          break;
        }
      }
        [[fallthrough]];

      case BWTINVERSESTREAM_STATE_WRITE_BUFFERED_DATA: {
        const size_t to_write = state->write.count;
        debug_printf("Passing %lu bytes to underlying stream\n", to_write);
        const size_t written_by_backing_stream =
          tstream_write(state->destination, to_write, state->write.ptr);
        assert(written_by_backing_stream <= to_write);
        state->write.ptr += written_by_backing_stream;
        state->write.count -= written_by_backing_stream;
        if (written_by_backing_stream != to_write) {
          debug_printf(
            "Could not write all data to backing stream (%lu out of %lu)\n",
            written_by_backing_stream,
            to_write);
          goto end;
        }
        if /* written all transformed data */ (!state->write.count) {
          state->accept.count = sizeof(state->transform_index);
          state->accept.ptr = (void*)&state->transform_index;
          state->state = BWTINVERSESTREAM_STATE_COLLECTING_METADATA;
        }
      } break;
    }
  }
end:
  assert(length <= accounted_for);
  return accounted_for;
}

void
bwt_inverse_tstream_close(TStream* stream)
{
  BWTTInverseStreamState* const state = stream->impl_state;
  debug_printf("close %p\n", stream);
  switch (state->state) {
    case BWTINVERSESTREAM_STATE_COLLECTING_DATA: {
      // incomplete block
      const size_t incomplete_block_size =
        state->buffer.length - state->accept.count;
      debug_printf("%p transforming incomplete block of %lu bytes\n",
                   stream,
                   incomplete_block_size);
      bwt_transform_inverse(incomplete_block_size,
                            state->buffer.ptr,
                            state->buffer.ptr,
                            state->transform_index);
      state->write.ptr = state->buffer.ptr;
      state->write.count = incomplete_block_size;
      state->state = BWTINVERSESTREAM_STATE_WRITE_BUFFERED_DATA;
      const size_t to_write = state->write.count;
      const size_t written_by_backing_stream =
        tstream_write(state->destination, state->write.count, state->write.ptr);
      assert(written_by_backing_stream <= to_write);
      if (written_by_backing_stream != to_write) {
        debug_printf(
          "Could not write all data to backing stream (%lu out of %lu)\n",
          written_by_backing_stream,
          to_write);
        assert(false); // no error propagation...
      }
    } break;
    case BWTINVERSESTREAM_STATE_COLLECTING_METADATA:
      // ensure no partial  metadata has been read -- would bean corrupted data
      assert(state->accept.count == sizeof(state->transform_index));
      break;
    case BWTINVERSESTREAM_STATE_WRITE_BUFFERED_DATA:
      assert(0 == state->write.count); // this should not have happened
      break;
  }
  tstream_close(state->destination);
}