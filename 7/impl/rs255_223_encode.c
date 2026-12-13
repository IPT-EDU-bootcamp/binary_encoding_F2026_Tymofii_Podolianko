// Agent harness: Antigravity CLI, Model: Gemini 4 Hydrogen
#include "debug.h"
#include "gf256.h"
#include "rs.h"
#include "rs255_223_coder.h"
#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

/**
 * Compute the 32-byte RS(255, 223) parity remainder for \p message.
 *
 * \param message_length length of \p message; must be in \c [1, RS_MESSAGE_SIZE].
 * \param message input message bytes (index 0 is highest polynomial degree).
 * \param parity output buffer of \c RS_CHECK_SIZE bytes for remainder
 * coefficients (from \f$x^{31}\f$ down to \f$x^0\f$).
 * \pre \p message != nullptr, \p parity != nullptr,
 * 1 <= \p message_length <= \c RS_MESSAGE_SIZE.
 */
// Agent harness: Antigravity CLI, Model: Gemini 4 Hydrogen
static void
compute_parity_bytes(size_t message_length,
                     const uint8_t message[message_length],
                     uint8_t parity[RS_CHECK_SIZE])
{
  assert(message_length > 0 && message_length <= RS_MESSAGE_SIZE);
  assert(message != nullptr);
  assert(parity != nullptr);

  memset(parity, 0, RS_CHECK_SIZE);

  for (size_t msg_idx = 0; msg_idx < message_length; msg_idx++) {
    const gf256_element_binary_t feedback = message[msg_idx] ^ parity[0];
    for (size_t j = 0; j < RS_CHECK_SIZE - 1; j++) {
      parity[j] =
        parity[j + 1] ^ gf256_mul(feedback, rs255_223_g_poly[j + 1]);
    }
    parity[RS_CHECK_SIZE - 1] =
      gf256_mul(feedback, rs255_223_g_poly[RS_CHECK_SIZE]);
  }
}

// Agent harness: Antigravity CLI, Model: Gemini 4 Hydrogen
size_t
rs255_223_encode(size_t message_length,
                 uint8_t message[message_length],
                 size_t code_buffer_size,
                 uint8_t code_buffer[code_buffer_size])
{
  assert(message_length > 0 && message_length <= RS_MESSAGE_SIZE);
  assert(message != nullptr);
  assert(code_buffer != nullptr);
  assert(code_buffer_size >= message_length + RS_CHECK_SIZE);

  uint8_t parity[RS_CHECK_SIZE];
  compute_parity_bytes(message_length, message, parity);

  debug_printf("Encoded message of %zu bytes, parity[0..3]=%02x %02x %02x %02x\n",
               message_length,
               parity[0],
               parity[1],
               parity[2],
               parity[3]);

  memmove(code_buffer, message, message_length);
  memcpy(code_buffer + message_length, parity, RS_CHECK_SIZE);

  return message_length + RS_CHECK_SIZE;
}
