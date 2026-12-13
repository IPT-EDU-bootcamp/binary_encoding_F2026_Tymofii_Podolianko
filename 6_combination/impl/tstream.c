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
tstream_from_file(TStream** tstream_ptr, FILE* file, enum TStreamMode mode)
{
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
  return tstream_from_file(tstream_ptr, file, mode);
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
      if (tstream->impl_close_function) {
        tstream->impl_close_function(tstream);
      }
      free(tstream->impl_state);
      free(tstream);
      break;
  }
  return false;
}

static inline size_t
tstream_dispatch_read(TStream* const tstream,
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
      tstream_dispatch_read(tstream, length - supplied, &destination[supplied]);
    debug_printf("%p read %lu\n", tstream, read);
    if (!read)
      break;
    supplied += read;
    debug_printf("%p supplied: %lu length: %lu\n", tstream, supplied, length);
  }
  return supplied;
}

size_t
tstream_write(TStream* tstream, size_t length, uint8_t source[length])
{
  assert(tstream->mode == TSTREAM_MODE_WRITE);
  size_t written = 0;

  switch (tstream->type) {
    case TSTREAM_TYPE_FILE:
      written = fwrite(source, 1, length, tstream->file);
      break;
    case TSTREAM_TYPE_IMPL:
      written = tstream->impl_write_function(tstream, length, source);
      break;
  }

  return written;
}
