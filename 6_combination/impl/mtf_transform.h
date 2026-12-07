#include <stddef.h>
#include <stdint.h>

void
mtf_transform(size_t length, uint8_t input[length], uint8_t output[length]);

void
mtf_transform_inverse(size_t length,
                      uint8_t input[length],
                      uint8_t output[length]);

// 0 1 2 3
// a b c d

// <- a a b a a c

// 0 1 2 3
// a b c d

// a -> 0  a -> 0

// b -> 1

// 0 1 2 3
// b a c d
// =======
// mapping
// 1 0 2 3
// a b c d

// a -> 1

// 0 1 2 3
// a b c d

// a -> 0

// c -> 2

// 0 1 2 3
// c a b d
// =======
// mapping
// 1 2 0 3
// a b c d

// a a b a a c -> 0 0 1 1 0 2

// 0 1 2 3
// a b c d

// <- 0 0 1 1 0 2
