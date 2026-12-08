#include "tstream.h"
#include "debug.h"
#include "tstream_private.h"
#include <assert.h>
#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

bool
tstream_open(TStream** tstream_ptr,
             const char path[const],
             enum TStreamMode mode)
{
  char* file_mode = "rb";
  switch (mode) {
    case TSTREAM_MODE_READ:
      file_mode = "rb";
      break;
    case TSTREAM_MODE_WRITE:
      file_mode = "wb";
  }
  FILE* file = fopen(path, file_mode);
  if (!file)
    return true;
  TStream* tstream = malloc(sizeof(*tstream));
  if (!tstream) {
    int preserved_errno = errno;
    fclose(file);
    errno = preserved_errno;
    return true;
  }
  tstream->mode = mode;
  tstream->type = TSTREAM_TYPE_FILE;
  tstream->file = file;
  debug_printf("New FILE TStream: %p\n", tstream);
  *tstream_ptr = tstream;
  return false;
}

bool
tstream_close(TStream* tstream)
{
  switch (tstream->type) {
    case TSTREAM_TYPE_FILE:
      int close_error = (0 == fclose(tstream->file));
      free(tstream);
      return close_error;
      break;
    case TSTREAM_TYPE_IMPL:
      free(tstream->impl_state);
      free(tstream);
      break;
  }
  return false;
}

static inline size_t
tstream_read_typed(TStream* const tstream,
                   size_t const length,
                   uint8_t destination[const length])
{
  switch (tstream->type) {
    case TSTREAM_TYPE_FILE: {
      const size_t read = fread(destination, 1, length, tstream->file);
      debug_printf("read %lu from FILE %p\n", read, tstream);
      return read;
    } break;
    case TSTREAM_TYPE_IMPL: {
      const size_t read =
        tstream->impl_read_function(tstream, length, destination);
      /* DEBUG */
      {
        for (size_t i = 0; i < read; i++) {
          debug_printf_continue("%02x ", destination[i]);
        }
        debug_printf_continue("\n");
      }
      /* END DEBUG */
      debug_printf("read %lu from TSTREAM_TYPE_IMPL %p\n", read, tstream);
      return read;
    } break;
  }
  return 0;
}

size_t
tstream_read(TStream* const tstream,
             size_t const length,
             uint8_t destination[const length])
{
  assert(tstream->mode == TSTREAM_MODE_READ);
  size_t supplied = 0;
  while (supplied < length) {
    const size_t read =
      tstream_read_typed(tstream, length - supplied, &destination[supplied]);
    debug_printf("%p read %lu\n", tstream, read);
    if (!read)
      break;
    supplied += read;
    debug_printf("%p supplied: %lu length: %lu\n", tstream, supplied, length);
  }
  return supplied;
}

size_t
tstream_write(TStream* tstream, size_t length, uint8_t source[length]);
