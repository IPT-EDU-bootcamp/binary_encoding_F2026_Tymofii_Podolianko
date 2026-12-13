// Agent harness: Antigravity CLI, Model: Gemini 4 Hydrogen
#include "rs_stream.h"
#include "debug.h"
#include "lzw_file.h"
#include "rs255_223_coder.h"
#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/**
 * Read up to \p max_len bytes from \p file, looping across partial reads until
 * \p max_len bytes are read, EOF is reached, or a read error occurs.
 *
 * \param file[in] open binary file handle.
 * \param max_len[in] maximum number of bytes to read.
 * \param dst[out] destination buffer of at least \p max_len bytes.
 * \returns total number of bytes read.
 * \pre \p file != nullptr, \p dst != nullptr || \p max_len == 0.
 */
// Agent harness: Antigravity CLI, Model: Gemini 4 Hydrogen
static size_t
read_full_block(FILE* file, size_t max_len, uint8_t dst[max_len])
{
  assert(file != nullptr);
  assert(dst != nullptr || max_len == 0);

  size_t total = 0;
  while (total < max_len) {
    const size_t n = fread(dst + total, 1, max_len - total, file);
    total += n;
    if (n == 0) {
      break;
    }
  }
  return total;
}

/**
 * Flush \p message_length buffered bytes as an RS(255, 223) codeword block to
 * \p stream->output_file.
 *
 * \param stream[in,out] active \ref RSWriteStream.
 * \param message_length[in] number of buffered bytes in \c [1, RS255_223_K].
 * \returns \c true on I/O error, \c false on success.
 * \pre \p stream != nullptr, 1 <= \p message_length <= \c RS255_223_K.
 */
// Agent harness: Antigravity CLI, Model: Gemini 4 Hydrogen
static bool
rs_write_flush_block(RSWriteStream* stream, size_t message_length)
{
  assert(stream != nullptr);
  assert(message_length >= 1 && message_length <= RS255_223_K);

  uint8_t code[RS255_223_N];
  const size_t code_len = rs255_223_encode(
    message_length, stream->buffer, sizeof(code), code);
  assert(code_len == message_length + RS255_223_2T);

  debug_printf("RS write block %zu: msg_len=%zu, code_len=%zu\n",
               stream->block_index,
               message_length,
               code_len);

  if (code_len != fwrite(code, 1, code_len, stream->output_file)) {
    perror("RS write");
    stream->error = true;
    return true;
  }

  stream->block_index++;
  stream->buffered = 0;
  return false;
}

/**
 * BitStream write callback for \ref RSWriteStream.
 *
 * \param ctx[in,out] \ref RSWriteStream pointer.
 * \param length[in] number of bytes to write.
 * \param src[in] source byte buffer.
 * \returns number of bytes accepted by the RS write stream.
 * \pre \p ctx != nullptr, \p src != nullptr || \p length == 0.
 */
// Agent harness: Antigravity CLI, Model: Gemini 4 Hydrogen
static size_t
rs_write_stream_write(void* ctx, size_t length, const uint8_t src[length])
{
  RSWriteStream* const stream = ctx;
  assert(stream != nullptr);
  assert(src != nullptr || length == 0);

  if (stream->error) {
    return 0;
  }

  size_t offset = 0;
  while (offset < length) {
    const size_t space = RS255_223_K - stream->buffered;
    const size_t take = (length - offset) < space ? (length - offset) : space;

    memcpy(stream->buffer + stream->buffered, src + offset, take);
    stream->buffered += take;
    offset += take;

    if (stream->buffered == RS255_223_K) {
      if (rs_write_flush_block(stream, RS255_223_K)) {
        return offset;
      }
    }
  }

  return offset;
}

/**
 * BitStream close callback for \ref RSWriteStream. Flushes any trailing
 * incomplete block (shortened RS codeword) and closes the underlying file.
 *
 * \param ctx[in,out] \ref RSWriteStream pointer.
 * \returns \c 0 on success, non-zero on error.
 * \pre \p ctx != nullptr.
 */
// Agent harness: Antigravity CLI, Model: Gemini 4 Hydrogen
static int
rs_write_stream_close(void* ctx)
{
  RSWriteStream* const stream = ctx;
  assert(stream != nullptr);

  if (!stream->error && stream->buffered > 0) {
    rs_write_flush_block(stream, stream->buffered);
  }

  if (fclose(stream->output_file) != 0) {
    stream->error = true;
  }

  return stream->error ? 1 : 0;
}

// Agent harness: Antigravity CLI, Model: Gemini 4 Hydrogen
void
rs_write_stream_init(RSWriteStream* stream, FILE* output_file)
{
  assert(stream != nullptr);
  assert(output_file != nullptr);

  *stream = (RSWriteStream){
    .output_file = output_file,
    .buffered = 0,
    .block_index = 0,
    .error = false,
  };
}

// Agent harness: Antigravity CLI, Model: Gemini 4 Hydrogen
BitStreamBackend
rs_write_stream_backend(RSWriteStream* stream)
{
  assert(stream != nullptr);

  return (BitStreamBackend){
    .read = nullptr,
    .write = rs_write_stream_write,
    .close = rs_write_stream_close,
    .ctx = stream,
  };
}

// Agent harness: Antigravity CLI, Model: Gemini 4 Hydrogen
bool
rs_write_stream_has_error(const RSWriteStream* stream)
{
  assert(stream != nullptr);
  return stream->error;
}

/**
 * Read, verify, and decode the next RS(255, 223) block into \p stream.
 *
 * \param stream[in,out] active \ref RSReadStream.
 * \returns \c true if a block was decoded into \p stream->decoded_buffer,
 * \c false on EOF or error.
 * \pre \p stream != nullptr.
 */
// Agent harness: Antigravity CLI, Model: Gemini 4 Hydrogen
static bool
rs_read_next_block(RSReadStream* stream)
{
  assert(stream != nullptr);

  if (stream->eof || stream->error) {
    return false;
  }

  uint8_t code[RS255_223_N];
  const size_t read_len =
    read_full_block(stream->input_file, RS255_223_N, code);

  if (ferror(stream->input_file)) {
    perror("RS read");
    stream->error = true;
    return false;
  }

  if (read_len == 0) {
    stream->eof = true;
    return false;
  }

  if (read_len <= RS255_223_2T) {
    fprintf(stderr,
            "RS decode error: irrecoverably corrupted block %zu "
            "(invalid length %zu)\n",
            stream->block_index,
            read_len);
    stream->error = true;
    return false;
  }

  RS255_223VerificationInfo info = { .errors = 0 };
  const size_t msg_len = rs255_223_decode(
    read_len, code, RS255_223_K, stream->decoded_buffer, &info);
  if (msg_len == 0) {
    fprintf(stderr,
            "RS decode error: irrecoverably corrupted block %zu\n",
            stream->block_index);
    stream->error = true;
    return false;
  }

  if (info.errors > 0) {
    fprintf(stderr,
            "RS block %zu: corrected %u error(s)\n",
            stream->block_index,
            info.errors);
  }

  debug_printf("RS read block %zu: code_len=%zu, msg_len=%zu, errors=%u\n",
               stream->block_index,
               read_len,
               msg_len,
               info.errors);

  stream->decoded_len = msg_len;
  stream->decoded_pos = 0;
  stream->block_index++;

  if (read_len < RS255_223_N) {
    stream->eof = true;
  }

  return true;
}

/**
 * BitStream read callback for \ref RSReadStream.
 *
 * \param ctx[in,out] \ref RSReadStream pointer.
 * \param length[in] number of bytes requested.
 * \param dst[out] destination byte buffer.
 * \returns number of decoded bytes written to \p dst.
 * \pre \p ctx != nullptr, \p dst != nullptr || \p length == 0.
 */
// Agent harness: Antigravity CLI, Model: Gemini 4 Hydrogen
static size_t
rs_read_stream_read(void* ctx, size_t length, uint8_t dst[length])
{
  RSReadStream* const stream = ctx;
  assert(stream != nullptr);
  assert(dst != nullptr || length == 0);

  size_t supplied = 0;
  while (supplied < length) {
    if (stream->decoded_pos >= stream->decoded_len) {
      if (!rs_read_next_block(stream)) {
        break;
      }
    }

    const size_t avail = stream->decoded_len - stream->decoded_pos;
    const size_t take = (length - supplied) < avail ? (length - supplied) : avail;
    memcpy(dst + supplied, stream->decoded_buffer + stream->decoded_pos, take);
    stream->decoded_pos += take;
    supplied += take;
  }

  return supplied;
}

/**
 * BitStream close callback for \ref RSReadStream.
 *
 * \param ctx[in,out] \ref RSReadStream pointer.
 * \returns \c 0 on success, non-zero on error.
 * \pre \p ctx != nullptr.
 */
// Agent harness: Antigravity CLI, Model: Gemini 4 Hydrogen
static int
rs_read_stream_close(void* ctx)
{
  RSReadStream* const stream = ctx;
  assert(stream != nullptr);

  if (fclose(stream->input_file) != 0) {
    stream->error = true;
  }
  return stream->error ? 1 : 0;
}

// Agent harness: Antigravity CLI, Model: Gemini 4 Hydrogen
void
rs_read_stream_init(RSReadStream* stream, FILE* input_file)
{
  assert(stream != nullptr);
  assert(input_file != nullptr);

  *stream = (RSReadStream){
    .input_file = input_file,
    .decoded_len = 0,
    .decoded_pos = 0,
    .block_index = 0,
    .eof = false,
    .error = false,
  };
}

// Agent harness: Antigravity CLI, Model: Gemini 4 Hydrogen
BitStreamBackend
rs_read_stream_backend(RSReadStream* stream)
{
  assert(stream != nullptr);

  return (BitStreamBackend){
    .read = rs_read_stream_read,
    .write = nullptr,
    .close = rs_read_stream_close,
    .ctx = stream,
  };
}

// Agent harness: Antigravity CLI, Model: Gemini 4 Hydrogen
bool
rs_read_stream_has_error(const RSReadStream* stream)
{
  assert(stream != nullptr);
  return stream->error;
}

// Agent harness: Antigravity CLI, Model: Gemini 4 Hydrogen
int
rs_verify_file(FILE* input_file, bool rs_mode)
{
  assert(input_file != nullptr);

  if (!rs_mode) {
    LZWFileHeader header;
    if (sizeof(header) != read_full_block(input_file, sizeof(header), (uint8_t*)&header)) {
      fprintf(stderr, "Verify error: could not read compressed file header\n");
      return 1;
    }
    if (header.rs) {
      fprintf(stderr,
              "Verify error: file is RS-protected; pass -R/--rs to verify\n");
      return 1;
    }
    debug_printf("File is not RS-protected; nothing to verify\n");
    return 0;
  }

  size_t block_index = 0;
  size_t corrected_blocks = 0;
  size_t rejected_blocks = 0;
  size_t corrected_errors = 0;
  bool damaged = false;
  bool header_invalid = false;
  uint8_t block[RS255_223_N];
  uint8_t decoded[RS255_223_K];

  while (true) {
    const size_t read_len = read_full_block(input_file, RS255_223_N, block);
    if (ferror(input_file)) {
      perror("RS verify");
      return 1;
    }
    if (read_len == 0) {
      break;
    }

    if (read_len <= RS255_223_2T) {
      fprintf(stderr, "%zu: rejected (invalid length %zu)\n", block_index, read_len);
      rejected_blocks++;
      damaged = true;
      block_index++;
      break;
    }

    if (!rs255_223_verify(read_len, block)) {
      damaged = true;
      RS255_223VerificationInfo info = { .errors = 0 };
      const size_t msg_len =
        rs255_223_decode(read_len, block, sizeof(decoded), decoded, &info);
      if (msg_len == 0) {
        fprintf(stderr, "%zu: rejected\n", block_index);
        rejected_blocks++;
      } else {
        fprintf(stderr, "%zu: corrected %u\n", block_index, info.errors);
        corrected_blocks++;
        corrected_errors += info.errors;
        if (block_index == 0) {
          if (msg_len < sizeof(LZWFileHeader)) {
            fprintf(stderr,
                    "Verify error: block 0 is too short for file header\n");
            header_invalid = true;
          } else {
            LZWFileHeader header;
            memcpy(&header, decoded, sizeof(header));
            if (!header.rs) {
              fprintf(
                stderr,
                "Verify error: file header indicates RS protection is disabled\n");
              header_invalid = true;
            }
          }
        }
      }
    } else if (block_index == 0) {
      if (read_len < sizeof(LZWFileHeader) + RS255_223_2T) {
        fprintf(stderr, "Verify error: block 0 is too short for file header\n");
        return 1;
      }
      LZWFileHeader header;
      memcpy(&header, block, sizeof(header));
      if (!header.rs) {
        fprintf(stderr,
                "Verify error: file header indicates RS protection is disabled\n");
        return 1;
      }
    }

    block_index++;
    if (read_len < RS255_223_N) {
      break;
    }
  }

  if (block_index == 0) {
    fprintf(stderr, "Verify error: empty RS-protected file\n");
    return 1;
  }

  if (header_invalid) {
    return 1;
  }

  printf("RS verify summary: blocks=%zu corrected_blocks=%zu "
         "rejected_blocks=%zu corrected_errors=%zu\n",
         block_index,
         corrected_blocks,
         rejected_blocks,
         corrected_errors);

  return damaged ? 2 : 0;
}
