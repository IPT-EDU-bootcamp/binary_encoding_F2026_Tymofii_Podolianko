#include "lzw_encoder.h"
#include "debug.h"
#include "lzw_dictionary.h"
#include "tstream.h"
#include <limits.h>

#if LZW_VARIABLE_INDEX_WIDTH
#define ENCODER_INITIAL_INDEX_WIDTH DICTIONARY_PREFILLED_INDEX_WIDTH
#else
#define ENCODER_INITIAL_INDEX_WIDTH (sizeof(index_t) * CHAR_BIT)
#endif

LZWEncoder
lzw_encoder_new(LZWEncoderConfiguration* const configuration)
{
  return (LZWEncoder){
    .current_prefix = INVALID_INDEX,
    .dictionary = lzw_dict_new(),
    .index_width = ENCODER_INITIAL_INDEX_WIDTH,
    .configuration = *configuration,
  };
}

void
lzw_encoder_destroy(LZWEncoder* encoder)
{
  lzw_dict_destroy(&encoder->dictionary);
}

inline static void
lzw_encoder_clear(LZWEncoder* encoder)
{
  encoder->index_width = ENCODER_INITIAL_INDEX_WIDTH;
  encoder->dictionary.count = 1 << sizeof(symbol_t) * CHAR_BIT;
  encoder->current_prefix = INVALID_INDEX;
}

static void
lzw_encoder_dictionary_add(LZWEncoder* encoder, symbol_t symbol, index_t prefix)
{
#if LZW_VARIABLE_INDEX_WIDTH
  const index_t added_index =
#endif
    lzw_dict_add(&encoder->dictionary, symbol, prefix);
#if LZW_VARIABLE_INDEX_WIDTH
  if (added_index == ((1 << encoder->index_width))) {
    encoder->index_width += 1;
    debug_printf("Encoder next code width %hu bits\n", encoder->index_width);
  }
#endif
}

bool
lzw_encoder_encode(LZWEncoder* encoder,
                   TStream* input_tstream,
                   LZWEncoderEncodeCallback* callback,
                   void* callback_arg)
{
  bool callback_requested_interrupt = false;
  symbol_t symbol;
  while (!callback_requested_interrupt &&
         sizeof(symbol) ==
           tstream_read(input_tstream, sizeof(symbol), &symbol)) {
  after_read:
    const index_t entry_index =
      lzw_dict_lookup(&encoder->dictionary, symbol, encoder->current_prefix);
    if (entry_index == INVALID_INDEX) {
      debug_printf("Emit code for %lu (%d bits)\n",
                   (size_t)encoder->current_prefix,
                   encoder->index_width);
      if (callback(encoder->index_width,
                   (void*)&encoder->current_prefix,
                   callback_arg))
        // keep encoder state consistent and stop before next iteration
        callback_requested_interrupt = true;
      if (encoder->dictionary.count >=
          encoder->configuration.dictionary_size_limit) {
        debug_printf("%s\n", "Encoder dictionary cleared");
        lzw_encoder_clear(encoder);
        encoder->current_prefix = INVALID_INDEX;
        goto after_read; // to process the symbol we read as if initializing
      } else {
        lzw_encoder_dictionary_add(encoder, symbol, encoder->current_prefix);
        encoder->current_prefix =
          lzw_dict_lookup(&encoder->dictionary, symbol, INVALID_INDEX);
        assert(encoder->current_prefix != INVALID_INDEX);
      }
    } else {
      encoder->current_prefix = entry_index;
    }
  }

  // this lab is not about implementing streams...
  bool error = false;
  // bool error = !(feof(input_stream) && !ferror(input_stream));

  if (callback_requested_interrupt)
    return error;

  if (!error && encoder->current_prefix != INVALID_INDEX) {
    debug_printf("Emit code for %lu (%hd bits)\n",
                 (size_t)encoder->current_prefix,
                 encoder->index_width);
    callback(
      encoder->index_width, (void*)&encoder->current_prefix, callback_arg);
  }

  return error;
}