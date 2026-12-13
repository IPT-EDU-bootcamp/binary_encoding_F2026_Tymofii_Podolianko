#include "bit_stream.h"
#include <assert.h>
#include <limits.h>
#include <stdbit.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#define BITS(x, count) (x & ((1 << (count)) - 1))

/**
 * Read up to \p length bytes from a \c FILE* backend context.
 *
 * \param ctx[in] \c FILE* handle cast as \c void*.
 * \param length[in] maximum number of bytes to read.
 * \param dst[out] destination buffer of at least \p length bytes.
 * \returns number of bytes read.
 * \pre \p ctx != nullptr, \p dst != nullptr || \p length == 0.
 */
// Agent harness: Antigravity CLI, Model: Gemini 4 Hydrogen
static size_t
stdio_backend_read(void* ctx, size_t length, uint8_t dst[length])
{
  assert(ctx != nullptr);
  assert(dst != nullptr || length == 0);
  return fread(dst, 1, length, (FILE*)ctx);
}

/**
 * Write up to \p length bytes to a \c FILE* backend context.
 *
 * \param ctx[in] \c FILE* handle cast as \c void*.
 * \param length[in] number of bytes to write.
 * \param src[in] source buffer of \p length bytes.
 * \returns number of bytes written.
 * \pre \p ctx != nullptr, \p src != nullptr || \p length == 0.
 */
// Agent harness: Antigravity CLI, Model: Gemini 4 Hydrogen
static size_t
stdio_backend_write(void* ctx, size_t length, const uint8_t src[length])
{
  assert(ctx != nullptr);
  assert(src != nullptr || length == 0);
  return fwrite(src, 1, length, (FILE*)ctx);
}

/**
 * Close a \c FILE* backend context.
 *
 * \param ctx[in] \c FILE* handle cast as \c void*.
 * \returns \c 0 on success, \c EOF on failure.
 * \pre \p ctx != nullptr.
 */
// Agent harness: Antigravity CLI, Model: Gemini 4 Hydrogen
static int
stdio_backend_close(void* ctx)
{
  assert(ctx != nullptr);
  return fclose((FILE*)ctx);
}

// Agent harness: Antigravity CLI, Model: Gemini 4 Hydrogen
int
OpenCustomBitStream(struct BitStream* BitStream,
                    enum BitStreamMode mode,
                    BitStreamBackend backend)
{
  assert(BitStream != nullptr);
  if (mode == read) {
    assert(backend.read != nullptr);
  } else {
    assert(backend.write != nullptr);
  }

  *BitStream = (struct BitStream){
    .mode = mode,
    .bitpos = 0,
    .backend = backend,
    .write_buffered = 0,
    .buffer = 0,
  };
  return 0;
}

int
OpenBitStream(struct BitStream* BitStream,
              const char path[],
              enum BitStreamMode mode)
{
  const char* fopen_mode = NULL;
  switch (mode) {
    case read:
      fopen_mode = "rb";
      break;
    case write:
      fopen_mode = "wb";
      break;
  }
  FILE* file = fopen(path, fopen_mode);
  if (NULL == file) {
    perror(__func__);
    return 1;
  }
  return OpenCustomBitStream(BitStream,
                             mode,
                             (BitStreamBackend){
                               .read = stdio_backend_read,
                               .write = stdio_backend_write,
                               .close = stdio_backend_close,
                               .ctx = file,
                             });
}

// Agent harness: Antigravity CLI, Model: Gemini 4 Hydrogen
// With following corrections:
// - Replaced FILE*/ungetc dependency with cached partial-byte state in BitStream
inline static size_t
backend_read_unaligned_bits(struct BitStream* const BitStream,
                            const size_t length,
                            uint8_t* const bitstream_bytes)
{
  assert(BitStream != nullptr);
  assert(BitStream->mode == read);
  assert(BitStream->backend.read != nullptr);

  if (!length)
    return 0;

  assert(bitstream_bytes != nullptr);

  uint8_t cache = BitStream->buffer;
  uint8_t available =
    (BitStream->bitpos == 0) ? 0 : (uint8_t)(8 - BitStream->bitpos);
  size_t remaining_bits = length;
  size_t out_idx = 0;
  uint8_t out_bit_offset = 0;

  while (remaining_bits > 0) {
    if (available == 0) {
      uint8_t next_byte = 0;
      if (1 != BitStream->backend.read(BitStream->backend.ctx, 1, &next_byte)) {
        break;
      }
      cache = next_byte;
      available = 8;
    }

    uint8_t take = available;
    if (remaining_bits < take) {
      take = (uint8_t)remaining_bits;
    }
    if ((uint8_t)(8 - out_bit_offset) < take) {
      take = (uint8_t)(8 - out_bit_offset);
    }

    const uint8_t mask = (take == 8) ? 0xFFu : (uint8_t)((1u << take) - 1u);
    const uint8_t chunk = (uint8_t)(cache & mask);

    if (out_bit_offset == 0) {
      bitstream_bytes[out_idx] = chunk;
    } else {
      bitstream_bytes[out_idx] |= (uint8_t)(chunk << out_bit_offset);
    }

    cache >>= take;
    available -= take;
    out_bit_offset += take;
    remaining_bits -= take;

    if (out_bit_offset == 8) {
      out_idx++;
      out_bit_offset = 0;
    }
  }

  BitStream->buffer = cache;
  BitStream->bitpos = (available == 0) ? 0 : (uint8_t)(8 - available);

  return length - remaining_bits;
}

size_t
ReadBitSequence(struct BitStream* BitStream,
                uint8_t* bitstream_bytes,
                size_t length)
{
  if (!length)
    return 0;
  return backend_read_unaligned_bits(BitStream, length, bitstream_bytes);
}

/// \pre any partial data for writing is in \p persistent_buffer , that is, not
/// already partially written to stream.
inline static size_t
backend_write_unaligned_bits(const BitStreamBackend* const backend,
                             const size_t length,
                             uint8_t* const bits,
                             unsigned _BitInt(3) * const persistent_buffer_count,
                             uint8_t* const persistent_buffer)
{
  size_t bits_to_write = length;
  unsigned _BitInt(3) buffer_count = *persistent_buffer_count;
  uint8_t buffer = *persistent_buffer;
  size_t input_idx = 0;

  while (bits_to_write >= 8) {
    buffer |= bits[input_idx] << buffer_count;
    if (1 != backend->write(backend->ctx, 1, &buffer)) {
      buffer &= (1 << buffer_count) - 1;
      goto end;
    }
    buffer = bits[input_idx] >> (8 - buffer_count);
    bits_to_write -= 8;
    input_idx += 1;
  }

  // bits_to_write < 8
  if (/* can not buffer remaining bits: */
      bits_to_write >=
      /* how much more we can buffer */
      (8 - buffer_count)) {
    buffer |= BITS(bits[input_idx], 8 - buffer_count) << buffer_count;
    if (1 != backend->write(backend->ctx, 1, &buffer)) {
      buffer &= (1 << buffer_count) - 1;
      goto end;
    }
    bits_to_write -= 8 - buffer_count;

    buffer = BITS(bits[input_idx] >> (8 - buffer_count), bits_to_write);
    buffer_count = bits_to_write;
    bits_to_write -= bits_to_write;
    input_idx += 1;
  }

  // bits_to_write < 8
  // bits_to_write <= (8 - buffer_count)
  // bits_to_write + buffer_count <= 8
  if (bits_to_write) {
    buffer |= BITS(bits[input_idx], bits_to_write) << buffer_count;
    buffer_count = bits_to_write + buffer_count;
    bits_to_write -= bits_to_write;
  }

end:
  *persistent_buffer_count = buffer_count;
  *persistent_buffer = buffer;
  return length - bits_to_write;
}

size_t
WriteBitSequence(struct BitStream* const BitStream,
                 uint8_t* const bits,
                 const size_t length)
{
  size_t written = backend_write_unaligned_bits(&BitStream->backend,
                                                length,
                                                bits,
                                                &BitStream->write_buffered,
                                                &BitStream->buffer);
  BitStream->bitpos += written;
  return written;
}

int
CloseBitStream(struct BitStream* BitStream)
{
  int err = 0;
  switch (BitStream->mode) {
    case write:
      if (BitStream->write_buffered) {
        if (1 != BitStream->backend.write(
                   BitStream->backend.ctx, 1, &BitStream->buffer)) {
          err = 1;
        }
      }
      break;
    case read:
      break;
  }
  if (BitStream->backend.close != nullptr) {
    const int close_err = BitStream->backend.close(BitStream->backend.ctx);
    if (close_err != 0) {
      err = close_err;
    }
  }
  return err;
}

#if _POSIX_C_SOURCE >= 1
int
OpenFdBitStream(struct BitStream* BitStream,
                const int fd,
                enum BitStreamMode mode)
{
  const char* file_mode = NULL;
  switch (mode) {
    case read:
      file_mode = "rb";
      break;
    case write:
      file_mode = "wb";
      break;
  }
  FILE* file = fdopen(fd, file_mode);
  if (NULL == file) {
    perror(__func__);
    return 1;
  }
  return OpenCustomBitStream(BitStream,
                             mode,
                             (BitStreamBackend){
                               .read = stdio_backend_read,
                               .write = stdio_backend_write,
                               .close = stdio_backend_close,
                               .ctx = file,
                             });
}
#endif
