#include "bit_stream.h"
#include "lzw_dictionary.h"
#include <stdint.h>

typedef struct
{
  size_t dictionary_size_limit;
} LZWDecoderConfiguration;

typedef struct
{
  uint8_t index_width;
  LZWDictionary dictionary;
  index_t previous_phrase;
  LZWDecoderConfiguration configuration;
} LZWDecoder;

/// Callback type for lzw_decoder_decode() callbacks.
/// If the callback returns \c true, decoding will stop.
typedef bool
LZWDecoderDecodeCallback(size_t length, symbol_t data[length], void* arg);

LZWDecoder
lzw_decoder_new(LZWDecoderConfiguration* configuration);

void
lzw_decoder_destroy(LZWDecoder* decoder);

bool
lzw_decoder_decode(LZWDecoder* decoder,
                   struct BitStream* input_stream,
                   LZWDecoderDecodeCallback callback,
                   void* callback_arg);
