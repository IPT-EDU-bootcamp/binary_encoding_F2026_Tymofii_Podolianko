#include <stdbit.h>
#include <stddef.h>
#include <stdio.h>

enum BitStreamMode : uint8_t
{
  read,
  write
};

struct BitStream
{
  enum BitStreamMode mode;
  unsigned _BitInt(3) bitpos;
  FILE* file;
  unsigned _BitInt(3) write_buffered;
  uint8_t buffer;
};

/// \returns \c 0 on success, non-zero value on error.
[[nodiscard]] int
OpenBitStream(struct BitStream* BitStream,
              const char path[],
              enum BitStreamMode mode);

/// \returns \c 0 on success, non-zero value on error.
int
CloseBitStream(struct BitStream* BitStream);

/// \returns the number of bits successfully read.
size_t
ReadBitSequence(struct BitStream* BitStream, uint8_t* bits, size_t length);

/// \returns the number of bits successfully written.
size_t
WriteBitSequence(struct BitStream* BitStream, uint8_t* bits, size_t length);

#if _POSIX_C_SOURCE >= 1
/// \returns \c 0 on success, non-zero value on error.
int
OpenFdBitStream(struct BitStream* BitStream,
                const int fd,
                enum BitStreamMode mode);
#endif
