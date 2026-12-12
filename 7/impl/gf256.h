#ifndef GF256_H
#define GF256_H

#include <stdint.h>

typedef uint8_t gf256_element_binary_t;
typedef uint16_t gf256_element_pow_t;

/**
 * Perform multiplication of \p a by \p b in GF(256).
 * \param a factor \p a in binary vector representation.
 * \param b factor \p b in binary vector representation.
 * \returns binary vector representation of \f$a \cdot b\f$.
 */
gf256_element_binary_t
gf256_mul(gf256_element_binary_t a, gf256_element_binary_t b);

#endif
