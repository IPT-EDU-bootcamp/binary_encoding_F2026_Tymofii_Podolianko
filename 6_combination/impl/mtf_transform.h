#include <stddef.h>
#include <stdint.h>

void
mtf_transform(size_t length, uint8_t input[length], uint8_t output[length]);

void
mtf_transform_inverse(size_t length,
                      uint8_t input[length],
                      uint8_t output[length]);
