#ifndef BIT_STREAM_H
#define BIT_STREAM_H

#include <stdbit.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

enum BitStreamMode : uint8_t
{
  read,
  write
};

typedef struct BitStreamBackend
{
  size_t (*read)(void* ctx, size_t length, uint8_t dst[length]);
  size_t (*write)(void* ctx, size_t length, const uint8_t src[length]);
  int (*close)(void* ctx);
  void* ctx;
} BitStreamBackend;

struct BitStream
{
  enum BitStreamMode mode;
  unsigned _BitInt(3) bitpos;
  struct BitStreamBackend backend;
  unsigned _BitInt(3) write_buffered;
  uint8_t buffer;
};

/// \returns \c 0 on success, non-zero value on error.
[[nodiscard]] int
OpenBitStream(struct BitStream* BitStream,
              const char path[],
              enum BitStreamMode mode);

/**
 * Initialize a \ref BitStream backed by a custom byte-stream backend.
 *
 * \param BitStream[out] stream instance to initialize.
 * \param mode[in] stream direction (\c read or \c write).
 * \param backend[in] byte I/O callbacks and context; \c backend.read must be
 * non-null in \c read mode, and \c backend.write must be non-null in \c write
 * mode.
 * \returns \c 0 on success, non-zero value on error.
 * \pre \p BitStream != nullptr, and the required callback for \p mode is
 * non-null.
 */
[[nodiscard]] int
OpenCustomBitStream(struct BitStream* BitStream,
                    enum BitStreamMode mode,
                    BitStreamBackend backend);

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

#endif
