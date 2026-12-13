#ifndef RS255_223_CODER_H
#define RS255_223_CODER_H

#include <stddef.h>
#include <stdint.h>

enum : size_t
{
  RS255_223_K = 223,
  RS255_223_N = 255,
  RS255_223_2T = 32,
};

typedef struct
{
  // Number of identified, and possibly corrected, errors
  uint8_t errors;
} RS255_223VerificationInfo;

/**
 * Encode a message in RS(255, 223).
 *
 * \param message_length[in] length of the \p message data block. It may not be
 * more than \c K.
 * \param message[in] buffer of \p message_length bytes of the message.
 * \param code_buffer_size[in] size of data accepted by \p code_buffer. May be
 * arbitrarily large, but must be sufficient to hold the created code.
 * \param code_buffer[out] buffer where to output created code.
 * \returns The actual length of the code written to \p code_buffer, which may
 * be less than \c N but not less than \c 2T+1 bytes for an incomplete block.
 */
size_t
rs255_223_encode(size_t message_length,
                 uint8_t message[message_length],
                 size_t code_buffer_size,
                 uint8_t code_buffer[code_buffer_size]);

/**
 * Decode an RS(255,223)-coded message with error-correction.
 *
 * \param code_length[in] length of the \p code block. It may not be more than
 * \c N.
 * \param code[in] buffer of \p code_length bytes of the code.
 * \param message_buffer_size[in]
 * \param message_buffer[out] verified and decoded message.
 * \param verification_info[out] nullable pointer to \ref
 * RS255_223VerificationInfo. May be \c nullptr for no info.
 * \returns The actual length of the message written to \p message_buffer, which
 * may be less than \c K bytes for an incomplete block. Returns 0 if the message
 * could not be recovered.
 */
size_t
rs255_223_decode(size_t code_length,
                 uint8_t code[code_length],
                 size_t message_buffer_size,
                 uint8_t message_buffer[message_buffer_size],
                 RS255_223VerificationInfo* verification_info);

/**
 * Verify an RS(255, 223)-coded block by computing its syndromes without
 * decoding or correcting errors.
 *
 * \param code_length[in] length of the \p code block. Must not exceed
 * \c RS255_223_N.
 * \param code[in] buffer of \p code_length bytes of the code.
 * \returns \c true if \p code_length > \c RS255_223_2T and all syndromes are
 * zero, \c false if the block length is invalid or any syndrome is non-zero.
 */
bool
rs255_223_verify(size_t code_length, uint8_t code[code_length]);

#endif
