#include "bit_stream.h"
#include <assert.h>
#include <limits.h>
#include <stdbit.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#define BITS(x, count) (x & ((1 << (count)) - 1))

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
  *BitStream = (struct BitStream){
    .mode = mode,
    .bitpos = 0,
    .file = file,
    .write_buffered = 0,
    .buffer = 0,
  };
  return 0;
}

inline static size_t
file_read_unaligned_bits(FILE* const file,
                         const size_t length,
                         uint8_t* const bitstream_bytes,
                         const unsigned _BitInt(3) shift)
{
  size_t remaining_bits = length;
  size_t bitstream_idx = 0;
  uint8_t cache;

  if (!length)
    return 0;

  if (1 != fread(&cache, 1, 1, file)) {
    perror(__func__);
    return 0;
  }

  if (/* we have read enough bits to satisfy the request */
      8 - shift >= remaining_bits) {
    if (/* some bits remain unused */
        8 - shift != remaining_bits) {
      ungetc(cache, file);
    }
    cache >>= shift;
    bitstream_bytes[0] = cache & ((1 << remaining_bits) - 1);
    remaining_bits -= remaining_bits;
    goto end;
  }

  cache >>= shift;

  uint8_t next_byte = 0xaa;
  while (remaining_bits >= 8) {
    size_t read = fread(&next_byte, 1, 1, file);
    if (1 != read) {
      perror(__func__);
      bitstream_bytes[bitstream_idx] = cache;
      remaining_bits -= (8 - shift);
      goto end;
    }
    bitstream_bytes[bitstream_idx++] = (next_byte << (8 - shift)) | cache;
    remaining_bits -= 8;
    cache = next_byte >> shift;
  }

  // (8 - shift) bits cached
  // remaining_bits < 8
  // have to read if remaining_bits > (8 - shift)
  // 8 > remaining_bits > (8 - shift)
  if (remaining_bits > (8 - shift)) {
    if (1 != fread(&next_byte, 1, 1, file)) {
      perror(__func__);
      remaining_bits -= (8 - shift);
      bitstream_bytes[bitstream_idx] = cache;
      goto end;
    }
    // we only read (remaining_bits - (8 - shift)) bits from the byte
    ungetc(next_byte, file);
    cache |= next_byte << (8 - shift);
  } else if (length >= 8 && (remaining_bits < (8 - shift))) {
    ungetc(next_byte, file);
  }

  // remaining_bits < 8
  // bits cached <= remaining_bits < 8
  if (remaining_bits) {
    bitstream_bytes[bitstream_idx] = cache & ((1 << remaining_bits) - 1);
    remaining_bits -= remaining_bits;
  }

end:
  return length - remaining_bits;
}

size_t
ReadBitSequence(struct BitStream* BitStream,
                uint8_t* bitstream_bytes,
                size_t length)
{
  if (!length)
    return 0;
  size_t read_bits;
  read_bits = file_read_unaligned_bits(
    BitStream->file, length, bitstream_bytes, BitStream->bitpos);
  BitStream->bitpos += read_bits;
  return read_bits;
}

/// \pre any partial data for writing is in \p persistent_buffer , that is, not
/// already partially written to stream.
inline static size_t
file_write_unaligned_bits(FILE* const file,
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
    if (1 != fwrite(&buffer, 1, 1, file)) {
      perror(__func__);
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
    if (1 != fwrite(&buffer, 1, 1, file)) {
      perror(__func__);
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
  size_t written = file_write_unaligned_bits(BitStream->file,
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
  switch (BitStream->mode) {
    case write:
      if (BitStream->write_buffered)
        if (1 != fwrite(&BitStream->buffer, 1, 1, BitStream->file))
          perror(__func__);
      break;
    case read:
      break;
  }
  return fclose(BitStream->file);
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
  *BitStream = (struct BitStream){
    .mode = mode,
    .bitpos = 0,
    .file = file,
    .write_buffered = 0,
    .buffer = 0,
  };
  return 0;
}
#endif
