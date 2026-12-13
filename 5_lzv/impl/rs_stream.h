// Agent harness: Antigravity CLI, Model: Gemini 4 Hydrogen
#ifndef RS_STREAM_H
#define RS_STREAM_H

#include "bit_stream.h"
#include "rs255_223_coder.h"
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

typedef struct
{
  FILE* output_file;
  uint8_t buffer[RS255_223_K];
  size_t buffered;
  size_t block_index;
  bool error;
} RSWriteStream;

typedef struct
{
  FILE* input_file;
  uint8_t decoded_buffer[RS255_223_K];
  size_t decoded_len;
  size_t decoded_pos;
  size_t block_index;
  bool eof;
  bool error;
} RSReadStream;

/**
 * Initialize a Reed-Solomon RS(255, 223) write stream wrapping \p output_file.
 *
 * \param stream[out] write stream state to initialize.
 * \param output_file[in] open binary file handle to write RS blocks to.
 * \pre \p stream != nullptr, \p output_file != nullptr.
 */
void
rs_write_stream_init(RSWriteStream* stream, FILE* output_file);

/**
 * Build a \ref BitStreamBackend backed by \p stream.
 *
 * \param stream[in] initialized \ref RSWriteStream.
 * \returns \ref BitStreamBackend configured for writing RS-encoded blocks.
 * \pre \p stream != nullptr.
 */
BitStreamBackend
rs_write_stream_backend(RSWriteStream* stream);

/**
 * Check whether \p stream encountered an encoding or I/O error.
 *
 * \param stream[in] \ref RSWriteStream instance.
 * \returns \c true if an error occurred, \c false otherwise.
 * \pre \p stream != nullptr.
 */
bool
rs_write_stream_has_error(const RSWriteStream* stream);

/**
 * Initialize a Reed-Solomon RS(255, 223) read stream wrapping \p input_file.
 *
 * \param stream[out] read stream state to initialize.
 * \param input_file[in] open binary file handle to read RS blocks from.
 * \pre \p stream != nullptr, \p input_file != nullptr.
 */
void
rs_read_stream_init(RSReadStream* stream, FILE* input_file);

/**
 * Build a \ref BitStreamBackend backed by \p stream.
 *
 * \param stream[in] initialized \ref RSReadStream.
 * \returns \ref BitStreamBackend configured for reading RS-decoded blocks.
 * \pre \p stream != nullptr.
 */
BitStreamBackend
rs_read_stream_backend(RSReadStream* stream);

/**
 * Check whether \p stream encountered a decoding, format, or I/O error.
 *
 * \param stream[in] \ref RSReadStream instance.
 * \returns \c true if an error occurred, \c false otherwise.
 * \pre \p stream != nullptr.
 */
bool
rs_read_stream_has_error(const RSReadStream* stream);

/**
 * Verify integrity of an LZW file by checking its header and (when \p rs_mode
 * is enabled) checking syndromes of every RS(255, 223) block without full
 * decoding.
 *
 * \param input_file[in] open binary file handle to verify.
 * \param rs_mode[in] \c true when the file is expected to be RS-protected.
 * \returns \c 0 if verification succeeded with no damaged blocks, \c 2 if any
 * blocks had non-zero syndromes or invalid RS block length, \c 1 on I/O or
 * header/usage error.
 * \pre \p input_file != nullptr.
 */
int
rs_verify_file(FILE* input_file, bool rs_mode);

#endif
