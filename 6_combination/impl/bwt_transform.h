#include <stddef.h>
#include <stdint.h>

size_t
bwt_transform(size_t input_length,
              uint8_t input[input_length],
              uint8_t output[input_length]);

void
bwt_transform_inverse(size_t length,
                      uint8_t input[length],
                      uint8_t output[length],
                      size_t index);