#include "bit_stream.h"
#include "bwt_inverse_tstream.h"
#include "bwt_tstream.h"
#include "debug.h"
#include "lzw_decoder.h"
#include "lzw_dictionary.h"
#include "lzw_encoder.h"
#include "lzw_file.h"
#include "mtf_inverse_tstream.h"
#include "mtf_tstream.h"
#include "rs_stream.h"
#include "tstream.h"
#include <alloca.h>
#include <assert.h>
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
#define TRANSFORM_BLOCK_SIZE 128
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
  "  -B, --bwt\n"                                                              \
  "         Apply Burrows-Wheeler transform\n"                                 \
  "  -M, --mtf\n"                                                              \
  "         Apply Move-To-Front transform\n"                                   \
  "  -R, --rs\n"                                                               \
  "         Add Reed-Solomon RS(255,223) integrity protection\n"               \
  "  -V, --verify\n"                                                           \
  "         Verify RS(255,223)-protected file blocks without decoding\n"       \
  "  -h, --help\n"                                                             \
  "         show this usage message\n"
// clang-format on

typedef struct
{
  struct BitStream* output_stream;
  bool* error;
} EncoderCodeOutputCallbackArg;

static bool
encoder_encode_callback(size_t code_bit_length, uint8_t* code, void* arg_)
{
  EncoderCodeOutputCallbackArg* arg = arg_;
  if (code_bit_length !=
      WriteBitSequence(arg->output_stream, code, code_bit_length)) {
    *arg->error = true;
    return true;
  }
  return false;
}

static bool
lzw_new_encoder_tstream(TStream** stream_ptr,
                        FILE* input_file,
                        bool bwt,
                        bool mtf)
{
  TStream* top_stream;

  {
    TStream* stream;
    if (tstream_from_file(&stream, input_file, TSTREAM_MODE_READ))
      return true;
    top_stream = stream;
  }

  if (bwt) {
    TStream* stream;
    uint8_t* const buffer = malloc(TRANSFORM_BLOCK_SIZE);
    assert(buffer);
    if (bwt_tstream_from_read_stream(
          &stream, top_stream, TRANSFORM_BLOCK_SIZE, buffer)) {
      tstream_close(top_stream);
      return true;
    }
    top_stream = stream;
  }

  if (mtf) {
    TStream* stream;
    uint8_t* const buffer = malloc(TRANSFORM_BLOCK_SIZE);
    assert(buffer);
    if (mtf_tstream_from_read_stream(
          &stream, top_stream, TRANSFORM_BLOCK_SIZE, buffer)) {
      tstream_close(top_stream);
      return true;
    }
    top_stream = stream;
  }

  *stream_ptr = top_stream;
  return false;
}

static bool
encode(FILE* const input_file,
       struct BitStream* const output_stream,
       LZWEncoderConfiguration encoder_configuration)
{
  bool error = false;
  EncoderCodeOutputCallbackArg callback_arg = {
    .output_stream = output_stream,
    .error = &error,
  };

  LZWFileHeader const file_header = {
    .dictionary_size_limit = encoder_configuration.dictionary_size_limit,
    .bwt = encoder_configuration.bwt,
    .mtf = encoder_configuration.mtf,
    .rs = encoder_configuration.rs,
  };
  if (sizeof(file_header) * CHAR_BIT !=
      WriteBitSequence(
        output_stream, (void*)&file_header, sizeof(file_header) * CHAR_BIT))
    return true;

  TStream* input_tstream;
  if (lzw_new_encoder_tstream(&input_tstream,
                              input_file,
                              encoder_configuration.bwt,
                              encoder_configuration.mtf))
    return true;

  LZWEncoder encoder = lzw_encoder_new(&encoder_configuration);
  error |= lzw_encoder_encode(
    &encoder, input_tstream, encoder_encode_callback, &callback_arg);
  lzw_encoder_destroy(&encoder);
  return error;
}

/// \returns \c true on error, \c false otherwise.
static bool
encoder(char* const input_file_path,
        char* const output_file_path,
        LZWEncoderConfiguration const encoder_configuration)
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
  RSWriteStream rs_stream;
  if (encoder_configuration.rs) {
    FILE* const output_file = fopen(output_file_path, "wb");
    if (nullptr == output_file)
      err(1, "could not open output file '%s' for writing", output_file_path);
    rs_write_stream_init(&rs_stream, output_file);
    if (OpenCustomBitStream(
          &output_stream, write, rs_write_stream_backend(&rs_stream)))
      err(1,
          "could not open output file '%s' as an RS bit stream for writing",
          output_file_path);
  } else {
    if (OpenBitStream(&output_stream, output_file_path, write))
      err(1,
          "could not open output file '%s' as a bit stream for writing",
          output_file_path);
  }

  error |= encode(input_file, &output_stream, encoder_configuration);

  if (CloseBitStream(&output_stream)) {
    warn("error closing output stream");
    error = true;
  }

  if (encoder_configuration.rs && rs_write_stream_has_error(&rs_stream)) {
    error = true;
  }

  return error;
}

typedef struct
{
  TStream* output_tstream;
  bool* error;
} DecoderPhraseOutputCallbackArg;

static bool
decoder_phrase_output_callback(size_t count, symbol_t phrase[count], void* arg_)
{
  DecoderPhraseOutputCallbackArg* arg = arg_;
  const auto length = sizeof(symbol_t) * count;
  const size_t written = tstream_write(arg->output_tstream, length, phrase);
  if (length != written) {
    debug_printf("written %lu but expected %lu\n", written, length);
    *arg->error = true;
    return true;
  }
  return false;
}

static bool
lzw_new_decoder_tstream(TStream** stream_ptr,
                        FILE* output_file,
                        bool bwt,
                        bool mtf)
{
  TStream* top_stream;

  {
    TStream* stream;
    if (tstream_from_file(&stream, output_file, TSTREAM_MODE_WRITE))
      return true;
    top_stream = stream;
  }

  if (bwt) {
    TStream* stream;
    uint8_t* const buffer = malloc(TRANSFORM_BLOCK_SIZE);
    assert(buffer);
    if (bwt_inverse_tstream_from_write_stream(
          &stream, top_stream, TRANSFORM_BLOCK_SIZE, buffer)) {
      assert(false); // no time to implement normally
    }
    top_stream = stream;
  }

  if (mtf) {
    TStream* stream;
    uint8_t* const buffer = malloc(TRANSFORM_BLOCK_SIZE);
    assert(buffer);
    if (mtf_inverse_tstream_from_write_stream(
          &stream, top_stream, TRANSFORM_BLOCK_SIZE, buffer)) {
      assert(false); // no time to implement normally
    }
    top_stream = stream;
  }

  *stream_ptr = top_stream;
  return false;
}

static bool
decode(struct BitStream* const input_stream,
       FILE* const output_file,
       bool const rs_mode)
{
  LZWFileHeader file_header;
  if (sizeof(file_header) * CHAR_BIT !=
      ReadBitSequence(
        input_stream, (void*)&file_header, sizeof(file_header) * CHAR_BIT)) {
    error(0, 0, "could not read compressed file header");
    return true;
  }
  if (rs_mode && !file_header.rs) {
    error(0, 0, "input file header indicates RS protection is disabled");
    return true;
  }
  if (!rs_mode && file_header.rs) {
    error(0, 0, "input file is RS-protected; pass -R/--rs to decode");
    return true;
  }
  TStream* tstream;

  if (lzw_new_decoder_tstream(
        &tstream, output_file, file_header.bwt, file_header.mtf))
    return true;

  bool err = false;
  DecoderPhraseOutputCallbackArg callback_arg = {
    .error = &err,
    .output_tstream = tstream,
  };

  LZWDecoderConfiguration configuration = (LZWDecoderConfiguration){
    .dictionary_size_limit = file_header.dictionary_size_limit,
  };

  debug_printf("LZWDecoderConfiguration: .dictionary_size_limit=%lu\n",
               configuration.dictionary_size_limit);

  LZWDecoder decoder = lzw_decoder_new(&configuration);
  err = lzw_decoder_decode(
    &decoder, input_stream, decoder_phrase_output_callback, &callback_arg);
  lzw_decoder_destroy(&decoder);

  tstream_close(tstream);

  return err;
}

/// \returns \c true on error, \c false otherwise.
static bool
decoder(char* const input_file_path,
        char* const output_file_path,
        bool const rs_mode)
{
  bool error = false;
  FILE* output_file = stdout;

  if (output_file_path)
    output_file = fopen(output_file_path, "wb");
  if (nullptr == output_file)
    err(1, "could not open output file '%s' for writing", output_file_path);

  struct BitStream input_stream;
  RSReadStream rs_stream;
  if (rs_mode) {
    FILE* input_file = nullptr;
    if (input_file_path) {
      input_file = fopen(input_file_path, "rb");
      if (nullptr == input_file)
        err(1, "could not open input file '%s' for reading", input_file_path);
    } else {
      int fd;
      {
#undef _UNISTD_H
#include <unistd.h>
        fd = dup(STDIN_FILENO);
      }
      input_file = fdopen(fd, "rb");
      if (nullptr == input_file)
        err(1, "could not open stdin for reading");
    }
    rs_read_stream_init(&rs_stream, input_file);
    if (OpenCustomBitStream(
          &input_stream, read, rs_read_stream_backend(&rs_stream)))
      err(1, "could not open input as an RS bit stream for reading");
  } else if (input_file_path) {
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

  error |= decode(&input_stream, output_file, rs_mode);

  if (rs_mode && rs_read_stream_has_error(&rs_stream))
    error = true;

  if (CloseBitStream(&input_stream))
    warn("error closing input stream");

  return error;
}

/**
 * Open \p input_file_path (or stdin) and run RS block verification without
 * full decoding.
 *
 * \param input_file_path[in] path to input file, or \c nullptr for stdin.
 * \param rs_mode[in] whether \c -R/--rs was specified.
 * \returns \c 0 if valid, \c 2 if damaged blocks were detected, \c 1 on I/O
 * or usage error.
 */
// Agent harness: Antigravity CLI, Model: Gemini 4 Hydrogen
static int
verify_input(char* const input_file_path, bool const rs_mode)
{
  FILE* input_file = stdin;
  bool close_input = false;
  if (input_file_path) {
    input_file = fopen(input_file_path, "rb");
    if (nullptr == input_file)
      err(1, "could not open input file '%s' for reading", input_file_path);
    close_input = true;
  }

  const int status = rs_verify_file(input_file, rs_mode);
  if (close_input) {
    fclose(input_file);
  }
  return status;
}

static struct option long_options[] = {
  { "help", no_argument, NULL, 'h' },
  { "input-file", required_argument, NULL, 'i' },
  { "output-file", required_argument, NULL, 'o' },
  { "decode", no_argument, NULL, 'd' },
  { "dictionary-size", optional_argument, NULL, 's' },
  { "bwt", no_argument, NULL, 'B' },
  { "mtf", no_argument, NULL, 'M' },
  { "rs", no_argument, NULL, 'R' },
  { "verify", no_argument, NULL, 'V' },
  { NULL, 0, NULL, 0 },
};

int
main(const int argc, char* const argv[const])
{
  bool decode = false;
  bool verify = false;
  char* input_file_path = NULL;
  char* output_file_path = NULL;
  size_t dictionary_size_limit = DEFAULT_DICTIONARY_SIZE;
  bool bwt = false;
  bool mtf = false;
  bool rs = false;
  int option = 0;

  while (-1 !=
         (option =
            getopt_long(argc, argv, "hi:o:ds:BMRV", long_options, NULL))) {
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
      case 'B':
        bwt = true;
        break;
      case 'M':
        mtf = true;
        break;
      case 'R':
        rs = true;
        break;
      case 'V':
        verify = true;
        break;
    }
  };

  if (decode && verify) {
    fprintf(stderr, "%s: -d and -V are mutually exclusive\n", argv[0]);
    return 1;
  }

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
  if (!decode && !verify && input_file_path != NULL &&
      output_file_path == NULL) {
    output_file_path =
      malloc(strlen(input_file_path) + sizeof(DEFAULT_FILENAME_EXTENSION));
    free_output_path = true;
    strcpy(output_file_path, input_file_path);
    strcat(output_file_path, DEFAULT_FILENAME_EXTENSION);
  }

  if (verify) {
    return verify_input(input_file_path, rs);
  }

  bool err;

  if (decode)
    err = decoder(input_file_path, output_file_path, rs);
  else
    err = encoder(input_file_path,
                  output_file_path,
                  (LZWEncoderConfiguration){
                    .dictionary_size_limit = dictionary_size_limit,
                    .bwt = bwt,
                    .mtf = mtf,
                    .rs = rs,
                  });
  if (err)
    error(0, 0, "processing error");

  if (free_output_path)
    free(output_file_path);

  return err;
}