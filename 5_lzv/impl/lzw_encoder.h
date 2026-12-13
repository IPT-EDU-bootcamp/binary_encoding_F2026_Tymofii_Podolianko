#include "lzw_dictionary.h"
#include "tstream.h"
#include <stdint.h>
#include <stdio.h>

typedef struct
{
  size_t dictionary_size_limit;
  bool bwt;
  bool mtf;
  bool rs;
} LZWEncoderConfiguration;

typedef struct
{
  index_t current_prefix;
  uint8_t index_width;
  LZWDictionary dictionary;
  LZWEncoderConfiguration const configuration;
} LZWEncoder;

/// Callback type for lzw_encoder_encode() callbacks.
/// If the callback returns \c true, encoding will stop.
typedef bool
LZWEncoderEncodeCallback(size_t code_bit_length, uint8_t* code, void* arg);

LZWEncoder
lzw_encoder_new(LZWEncoderConfiguration* configuration);

void
lzw_encoder_destroy(LZWEncoder* encoder);

bool
lzw_encoder_encode(LZWEncoder* encoder,
                   TStream* input_tstream,
                   LZWEncoderEncodeCallback callback,
                   void* callback_arg);
