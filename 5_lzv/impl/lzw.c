#include "bit_stream.h"
#include "debug.h"
#include "lzw_dictionary.h"
#include <alloca.h>
#include <bits/getopt_core.h>
#include <err.h>
#include <error.h>
#include <getopt.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DEFAULT_FILENAME_EXTENSION ".lzw"
#define DEFAULT_DICTIONARY_SIZE 4096
#define str_(arg) #arg
#define str(arg) str_(arg)

// clang-format off
#define DETAILED_USAGE                                                         \
  "Usage: %s [OPTION]...\n"                                                    \
  "LZW compress and decompress.\n"                                             \
  "\n"                                                                         \
  "OPTIONS:\n"                                                                 \
  "  -d, --decode\n"                                                           \
  "         decode data\n"                                                     \
  "  -i, --input-file=FILE\n"                                                  \
  "         input data from PATH\n"                                            \
  "         (default: read from stdin)\n"                                      \
  "  -o, --output-file=FILE\n"                                                 \
  "         output data to PATH. \n"                                           \
  "         (default: write to stdout;\n"                                      \
  "         \"<input-file>" DEFAULT_FILENAME_EXTENSION                         \
  "\" if encoding and input file specified)\n"                                 \
  "  -s, --dictionary-size=N\n"                                                \
  "         Limit dictionary size to N entries\n"                              \
  "         (default: " str(DEFAULT_DICTIONARY_SIZE) ")\n"                     \
  "  -h, --help\n"                                                             \
  "         show this usage message\n"
// clang-format on

// typedef struct
// {
//   /// Maximum number of entries that the dictionary implementation can hold.
//   size_t max_dictionary_size;
//   /// How the coders should handle dictionary overflow. `clear`, `freeze`.
//   int dictionary_overflow_action;
// } CoderConfig;

typedef struct
{
  size_t dictionary_size_limit;
} LZWEncoderConfiguration;

static bool
encode(FILE* const input_file, struct BitStream* const output_stream)
{
  bool error = false;

  LZWDictionary dictionary_ = lzw_dict_new();
  LZWDictionary* const dictionary = &dictionary_;
  index_t prefix_idx = INVALID_INDEX;
#if LZW_VARIABLE_INDEX_WIDTH
  uint8_t index_width = 9; // hax
#else
  uint8_t index_width = sizeof(index_t) * CHAR_BIT;
#endif
  symbol_t symbol;
  while (1 == fread(&symbol, sizeof(symbol), 1, input_file)) {
    const index_t entry_index = lzw_dict_lookup(dictionary, symbol, prefix_idx);
    if (entry_index == INVALID_INDEX) {
      debug_printf(
        "Emit code for %lu (%d bits)\n", (size_t)prefix_idx, index_width);
      if (index_width !=
          WriteBitSequence(output_stream, (void*)&prefix_idx, index_width)) {
        error = true;
        break;
      }
      if (lzw_dict_add(dictionary, symbol, prefix_idx) ==
          ((1 << index_width) - 1)) {
#if LZW_VARIABLE_INDEX_WIDTH
        index_width += 1;
        debug_printf("Encoder next code width %hu bits\n", index_width);
#endif
      }
      prefix_idx = lzw_dict_lookup(dictionary, symbol, INVALID_INDEX);
      assert(prefix_idx != INVALID_INDEX);
    } else {
      prefix_idx = entry_index;
    }
  }

  debug_printf("Emit %lu\n", (size_t)prefix_idx);
  if (!error)
    error |= (index_width ==
              WriteBitSequence(output_stream, (void*)&prefix_idx, index_width));

  error = error || !(feof(input_file) && !ferror(input_file));

  lzw_dict_destroy(dictionary);

  return error;
}

/// \returns \c true on error, \c false otherwise.
static bool
encoder(char* const input_file_path, char* const output_file_path)
{
  bool error = false;
  FILE* input_file = stdin;

  if (input_file_path)
    input_file = fopen(input_file_path, "rb");
  else {
    fprintf(stderr, "Provide the path to input file for encoding.\n");
    exit(1);
  }
  if (NULL == input_file)
    err(1, "could not open input file '%s' for reading", input_file_path);

  assert(output_file_path);

  struct BitStream output_stream;
  if (OpenBitStream(&output_stream, output_file_path, write))
    err(1,
        "could not open output file '%s' as a bit stream for writing",
        output_file_path);

  error |= encode(input_file, &output_stream);

  if (CloseBitStream(&output_stream))
    warn("error closing output stream");

  return error;
}

typedef struct
{
  FILE* output_file;
  bool* error;
} CallbackArg;

static void
decoder_write_phrase_callback(size_t count, symbol_t phrase[count], void* arg)
{
  CallbackArg* ca = arg;
  // {
  //   char* buffer = alloca(count + 1);
  //   memcpy(buffer, phrase, count);
  //   buffer[count] = '\0';
  //   fprintf(stderr, "%s", buffer);
  // }
  fwrite(phrase, count, sizeof(symbol_t), ca->output_file);
  *ca->error = false;
}

static bool
decode(struct BitStream* const input_stream, FILE* const output_file)
{
  bool err = false;

  CallbackArg ca = {
    .error = &err,
    .output_file = output_file,
  };

  LZWDictionary dictionary_ = lzw_dict_new();
  LZWDictionary* const dictionary = &dictionary_;
#if LZW_VARIABLE_INDEX_WIDTH
  uint8_t index_width = 9; // hax
#else
  uint8_t index_width = sizeof(index_t) * CHAR_BIT;
#endif
  index_t phrase;
  index_t prev_phrase = INVALID_INDEX;

  // # INITIAL READ

  if (index_width !=
      ReadBitSequence(input_stream, (void*)&phrase, index_width)) {
    fprintf(stderr, "input file too short");
    err = true;
    goto destroy_dictionary;
  }

  if (!(phrase <= dictionary->count)) {
    err = true;
    error(0, 0, "Read unexpected index %ld!", (size_t)phrase);
    goto destroy_dictionary;
  }

  debug_printf(
    "Read %lu=%#lX (%d bits)\n", (size_t)phrase, (size_t)phrase, index_width);

  lzw_dictionary_with_phrase(
    dictionary, phrase, decoder_write_phrase_callback, &ca);

  prev_phrase = phrase;

  // # BUILD DICTIONARY LOOP
  while (!err && (phrase = 0,
                  index_width == ReadBitSequence(input_stream,
                                                 (void*)&phrase,
                                                 /* reads 8 here, why? */
                                                 index_width))) {
    debug_printf(
      "Read %lu=%#lX (%d bits)\n", (size_t)phrase, (size_t)phrase, index_width);

    if (!(phrase <= dictionary->count)) {
      err = true;
      error(0, 0, "Read unexpected index %ld!", (size_t)phrase);
      break;
    }

    if /* phrase in dictionary */ (phrase < dictionary->count) {
      index_t phrase_first_idx =
        lzw_dictionary_phrase_first(dictionary, phrase);
      debug_printf("Phrase %lu first index %lu symbol %lu (%c)\n",
                   (size_t)phrase,
                   (size_t)phrase_first_idx,
                   (size_t)dictionary->symbol[phrase_first_idx],
                   dictionary->symbol[phrase_first_idx]);
      if (lzw_dict_add(dictionary,
                       dictionary->symbol[phrase_first_idx],
                       prev_phrase) == ((1 << index_width) - 2)) {
#if LZW_VARIABLE_INDEX_WIDTH
        index_width += 1;
        debug_printf("Decoder next code width %hu bits\n", index_width);
#endif
      }
    }

    else /* new index */ {
      debug_printf("Decoder special case for phrase %lu\n", (size_t)phrase);
      const auto previous_phrase_first_sym =
        dictionary
          ->symbol[lzw_dictionary_phrase_first(dictionary, prev_phrase)];
      const auto new_index =
        lzw_dict_add(dictionary, previous_phrase_first_sym, prev_phrase);
      assert(new_index == phrase);
      if (new_index == ((1 << index_width) - 2)) {
#if LZW_VARIABLE_INDEX_WIDTH
        index_width += 1;
        debug_printf("Decoder next code width %hu bits\n", index_width);
#endif
      }
    }

    prev_phrase = phrase;
    lzw_dictionary_with_phrase(
      dictionary, phrase, decoder_write_phrase_callback, &ca);
    phrase = 0;
  }

destroy_dictionary:
  lzw_dict_destroy(dictionary);

  return err;
}

/// \returns \c true on error, \c false otherwise.
static bool
decoder(char* const input_file_path, char* const output_file_path)
{
  bool error = false;
  FILE* output_file = stdout;

  if (output_file_path)
    output_file = fopen(output_file_path, "wb");
  if (nullptr == output_file)
    err(1, "could not open output file '%s' for writing", output_file_path);

  struct BitStream input_stream;
  if (input_file_path) {
    error = OpenBitStream(&input_stream, input_file_path, read);
    if (error)
      err(1,
          "could not open input file '%s' as a bit stream for reading",
          input_file_path);
  } else {
    int fd;
    {
#undef _UNISTD_H
#include <unistd.h>
      fd = dup(STDIN_FILENO);
    }
    error = OpenFdBitStream(&input_stream, fd, read);
    if (error)
      err(1, "could not open stdin as a bit stream for reading");
  }

  error |= decode(&input_stream, output_file);
  error |= !(feof(input_stream.file) && !ferror(input_stream.file));

  if (CloseBitStream(&input_stream))
    warn("error closing input stream");

  return error;
}

static struct option long_options[] = {
  { "help", no_argument, NULL, 'h' },
  { "input-file", required_argument, NULL, 'i' },
  { "output-file", required_argument, NULL, 'o' },
  { "decode", no_argument, NULL, 'd' },
  { "dictionary-size", optional_argument, NULL, 's' },
  { NULL, 0, NULL, 0 },
};

int
main(const int argc, char* const argv[const])
{
  bool decode = false;
  char* input_file_path = NULL;
  char* output_file_path = NULL;
  size_t dictionary_size_limit = DEFAULT_DICTIONARY_SIZE;

  int option = 0;

  while (-1 !=
         (option = getopt_long(argc, argv, "hi:o:ds:", long_options, NULL))) {
    switch (option) {
      case 'h':
        printf(DETAILED_USAGE, argv[0]);
        return 0;
        break;
      case '?':
        fprintf(stderr, "Try '%s --help' for usage.\n", argv[0]);
        return 1;
        break;
      case 's':
        dictionary_size_limit = strtoull(optarg, nullptr, 0);
        if (0 == dictionary_size_limit) {
          error(1, 0, "Illegal dictionary size '%s'", optarg);
        }
        break;
      case 'i':
        input_file_path = optarg;
        break;
      case 'o':
        output_file_path = optarg;
        break;
      case 'd':
        decode = true;
        break;
    }
  };

  switch (argc - optind) {
    case 0:
      break;
    default:
      fprintf(stderr,
              "%1$s: extra arguments\n"
              "Try '%1$s --help' for usage.\n",
              argv[0]);
      return 1;
      break;
  }

  bool free_output_path = false;
  if (!decode && input_file_path != NULL && output_file_path == NULL) {
    output_file_path =
      malloc(strlen(input_file_path) + sizeof(DEFAULT_FILENAME_EXTENSION));
    free_output_path = true;
    strcpy(output_file_path, input_file_path);
    strcat(output_file_path, DEFAULT_FILENAME_EXTENSION);
  }

  bool error;

  if (decode)
    error = decoder(input_file_path, output_file_path);
  else
    error = encoder(input_file_path, output_file_path);

  if (free_output_path)
    free(output_file_path);

  return error;
}