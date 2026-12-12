#ifndef GF256_H
#define GF256_H

#include <stdint.h>

typedef uint8_t gf256_element_binary_t;
typedef uint16_t gf256_element_pow_t;

gf256_element_binary_t
gf256_mul(gf256_element_binary_t a, gf256_element_binary_t b);

#endif
