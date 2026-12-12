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

/**
 * Compute multiplicative inverse of \p element in GF(256).
 *
 * \param element non-zero field element in binary vector representation.
 * \returns binary vector representation of \f$element^{-1}\f$.
 * \pre \p element must not be 0.
 */
gf256_element_binary_t
gf256_inv(gf256_element_binary_t element);

/**
 * Perform division of \p dividend by \p divisor in GF(256).
 *
 * \param dividend dividend in binary vector representation.
 * \param divisor non-zero divisor in binary vector representation.
 * \returns binary vector representation of \f$dividend / divisor\f$.
 * \pre \p divisor must not be 0.
 */
gf256_element_binary_t
gf256_div(gf256_element_binary_t dividend, gf256_element_binary_t divisor);

#endif
