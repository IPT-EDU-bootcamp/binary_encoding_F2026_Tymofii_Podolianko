#include "lzw_encoder.h"
#include "debug.h"
#include "lzw_dictionary.h"
#include <limits.h>

LZWEncoder
lzw_encoder_new(LZWEncoderConfiguration* const _)
{
  return (LZWEncoder){
    .dictionary = lzw_dict_new(),
#if LZW_VARIABLE_INDEX_WIDTH
    .index_width = 8,
#else
    .index_width = sizeof(index_t) * CHAR_BIT,
#endif
  };
}

void
lzw_encoder_destroy(LZWEncoder* encoder)
{
  lzw_dict_destroy(&encoder->dictionary);
}

bool
lzw_encoder_encode(LZWEncoder* encoder,
                   FILE* input_stream,
                   LZWEncoderEncodeCallback* callback,
                   void* callback_arg)
{
  index_t prefix_idx = INVALID_INDEX;
  bool callback_requested_interrupt = false;
  symbol_t symbol;
  while (!callback_requested_interrupt &&
         1 == fread(&symbol, sizeof(symbol), 1, input_stream)) {
    const index_t entry_index =
      lzw_dict_lookup(&encoder->dictionary, symbol, prefix_idx);
    if (entry_index == INVALID_INDEX) {
      debug_printf("Emit code for %lu (%d bits)\n",
                   (size_t)prefix_idx,
                   encoder->index_width);
      if (callback(encoder->index_width, (void*)&prefix_idx, callback_arg))
        // keep encoder state consistent and stop before next iteration
        callback_requested_interrupt = true;
#if LZW_VARIABLE_INDEX_WIDTH
      const auto added_index =
        lzw_dict_add(&encoder->dictionary, symbol, prefix_idx);
      if (added_index == ((1 << encoder->index_width))) {
        encoder->index_width += 1;
        debug_printf("Encoder next code width %hu bits\n",
                     encoder->index_width);
      }
#else
      lzw_dict_add(&encoder->dictionary, symbol, prefix_idx);
#endif
      prefix_idx = lzw_dict_lookup(&encoder->dictionary, symbol, INVALID_INDEX);
      assert(prefix_idx != INVALID_INDEX);
    } else {
      prefix_idx = entry_index;
    }
  }

  bool error = !(feof(input_stream) && !ferror(input_stream));

  if (callback_requested_interrupt)
    return error;

  if (!error) {
    debug_printf("Emit code for %lu (%hd bits)\n",
                 (size_t)prefix_idx,
                 encoder->index_width);
    callback(encoder->index_width, (void*)&prefix_idx, callback_arg);
  }

  return error;
}