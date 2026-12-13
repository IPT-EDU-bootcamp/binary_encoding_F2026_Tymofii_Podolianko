// Agent harness: Antigravity CLI, Model: Gemini 4 Hydrogen
#include "debug.h"
#include "rs255_223_coder.h"
#include <assert.h>
#include <err.h>
#include <errno.h>
#include <getopt.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DEFAULT_FILENAME_EXTENSION ".rs"

// clang-format off
#define DETAILED_USAGE                                                         \
  "Usage: %s [OPTION]...\n"                                                    \
  "Reed-Solomon RS(255, 223) encode, decode, and verify files.\n"              \
  "\n"                                                                         \
  "OPTIONS:\n"                                                                 \
  "  -d, --decode\n"                                                           \
  "         decode data with error correction\n"                               \
  "  -V, --verify\n"                                                           \
  "         verify block syndromes without decoding (exit 2 if damaged)\n"     \
  "  -i, --input-file=FILE\n"                                                  \
  "         input data from FILE (default: stdin)\n"                           \
  "  -o, --output-file=FILE\n"                                                 \
  "         output data to FILE\n"                                             \
  "         (default: stdout; \"<input-file>" DEFAULT_FILENAME_EXTENSION       \
  "\" when encoding with -i)\n"                                                \
  "  -h, --help\n"                                                             \
  "         show this usage message\n"
// clang-format on

/**
 * Read up to \p max_len bytes from \p file across partial reads until \p max_len
 * bytes are collected, EOF is reached, or an I/O error occurs.
 *
 * \param file[in] open binary file handle.
 * \param max_len[in] maximum number of bytes to read.
 * \param dst[out] destination buffer of at least \p max_len bytes.
 * \returns total number of bytes read.
 * \pre \p file != nullptr, \p dst != nullptr || \p max_len == 0.
 */
// Agent harness: Antigravity CLI, Model: Gemini 4 Hydrogen
static size_t
read_full_block(FILE* file, size_t max_len, uint8_t dst[max_len])
{
  assert(file != nullptr);
  assert(dst != nullptr || max_len == 0);

  size_t total = 0;
  while (total < max_len) {
    const size_t n = fread(dst + total, 1, max_len - total, file);
    total += n;
    if (n == 0) {
      break;
    }
  }
  return total;
}

/**
 * Encode \p input_file into systematic RS(255, 223) blocks written to
 * \p output_file. An empty input produces an empty output.
 *
 * \param input_file[in] open binary input stream.
 * \param output_file[in] open binary output stream.
 * \returns \c 0 on success, \c 1 on I/O error.
 * \pre \p input_file != nullptr, \p output_file != nullptr.
 */
// Agent harness: Antigravity CLI, Model: Gemini 4 Hydrogen
static int
encode_stream(FILE* input_file, FILE* output_file)
{
  assert(input_file != nullptr);
  assert(output_file != nullptr);

  uint8_t msg[RS255_223_K];
  uint8_t code[RS255_223_N];
  [[maybe_unused]] size_t block_index = 0;

  while (true) {
    const size_t msg_len = read_full_block(input_file, RS255_223_K, msg);
    if (ferror(input_file)) {
      perror("read input");
      return 1;
    }
    if (msg_len == 0) {
      break;
    }

    const size_t code_len =
      rs255_223_encode(msg_len, msg, sizeof(code), code);
    debug_printf("Encoded block %zu: msg_len=%zu, code_len=%zu\n",
                 block_index,
                 msg_len,
                 code_len);

    if (code_len != fwrite(code, 1, code_len, output_file)) {
      perror("write output");
      return 1;
    }

    block_index++;
    if (msg_len < RS255_223_K) {
      break;
    }
  }

  return 0;
}

/**
 * Decode RS(255, 223) blocks from \p input_file with error correction and write
 * recovered message bytes to \p output_file.
 *
 * \param input_file[in] open binary input stream.
 * \param output_file[in] open binary output stream.
 * \returns \c 0 on success, \c 1 on I/O, format, or unrecoverable block error.
 * \pre \p input_file != nullptr, \p output_file != nullptr.
 */
// Agent harness: Antigravity CLI, Model: Gemini 4 Hydrogen
static int
decode_stream(FILE* input_file, FILE* output_file)
{
  assert(input_file != nullptr);
  assert(output_file != nullptr);

  uint8_t code[RS255_223_N];
  uint8_t msg[RS255_223_K];
  size_t block_index = 0;

  while (true) {
    const size_t code_len = read_full_block(input_file, RS255_223_N, code);
    if (ferror(input_file)) {
      perror("read input");
      return 1;
    }
    if (code_len == 0) {
      break;
    }

    if (code_len <= RS255_223_2T) {
      fprintf(stderr,
              "RS decode error: irrecoverably corrupted block %zu "
              "(invalid length %zu)\n",
              block_index,
              code_len);
      return 1;
    }

    RS255_223VerificationInfo info = { .errors = 0 };
    const size_t msg_len =
      rs255_223_decode(code_len, code, sizeof(msg), msg, &info);
    if (msg_len == 0) {
      fprintf(stderr,
              "RS decode error: irrecoverably corrupted block %zu\n",
              block_index);
      return 1;
    }

    if (info.errors > 0) {
      fprintf(stderr,
              "RS block %zu: corrected %u error(s)\n",
              block_index,
              info.errors);
    }

    debug_printf("Decoded block %zu: code_len=%zu, msg_len=%zu, errors=%u\n",
                 block_index,
                 code_len,
                 msg_len,
                 info.errors);

    if (msg_len != fwrite(msg, 1, msg_len, output_file)) {
      perror("write output");
      return 1;
    }

    block_index++;
    if (code_len < RS255_223_N) {
      break;
    }
  }

  return 0;
}

/**
 * Verify syndromes of all RS(255, 223) blocks in \p input_file without full
 * decoding or modification. Reports zero-based indices of damaged blocks to
 * \c stderr.
 *
 * \param input_file[in] open binary input stream.
 * \returns \c 0 if all blocks are valid (or file is empty), \c 2 if any block
 * has non-zero syndromes or invalid trailing length, \c 1 on I/O error.
 * \pre \p input_file != nullptr.
 */
// Agent harness: Antigravity CLI, Model: Gemini 4 Hydrogen
static int
verify_stream(FILE* input_file)
{
  assert(input_file != nullptr);

  uint8_t block[RS255_223_N];
  size_t block_index = 0;
  bool damaged = false;

  while (true) {
    const size_t code_len = read_full_block(input_file, RS255_223_N, block);
    if (ferror(input_file)) {
      perror("read input");
      return 1;
    }
    if (code_len == 0) {
      break;
    }

    if (code_len <= RS255_223_2T) {
      fprintf(stderr,
              "Damaged block %zu (invalid length %zu)\n",
              block_index,
              code_len);
      damaged = true;
      break;
    }

    if (!rs255_223_verify(code_len, block)) {
      fprintf(stderr, "%zu\n", block_index);
      damaged = true;
    }

    block_index++;
    if (code_len < RS255_223_N) {
      break;
    }
  }

  return damaged ? 2 : 0;
}

static struct option const long_options[] = {
  { "help", no_argument, nullptr, 'h' },
  { "decode", no_argument, nullptr, 'd' },
  { "verify", no_argument, nullptr, 'V' },
  { "input-file", required_argument, nullptr, 'i' },
  { "output-file", required_argument, nullptr, 'o' },
  { nullptr, 0, nullptr, 0 },
};

// Agent harness: Antigravity CLI, Model: Gemini 4 Hydrogen
int
main(const int argc, char* const argv[const])
{
  bool decode = false;
  bool verify = false;
  const char* input_file_path = nullptr;
  char* output_file_path = nullptr;
  int option = 0;

  while (-1 !=
         (option = getopt_long(argc, argv, "hdVi:o:", long_options, nullptr))) {
    switch (option) {
      case 'h':
        printf(DETAILED_USAGE, argv[0]);
        return 0;
      case '?':
        fprintf(stderr, "Try '%s --help' for usage.\n", argv[0]);
        return 1;
      case 'd':
        decode = true;
        break;
      case 'V':
        verify = true;
        break;
      case 'i':
        input_file_path = optarg;
        break;
      case 'o':
        output_file_path = optarg;
        break;
    }
  }

  if (optind < argc) {
    fprintf(stderr,
            "%1$s: extra arguments\n"
            "Try '%1$s --help' for usage.\n",
            argv[0]);
    return 1;
  }

  if (decode && verify) {
    fprintf(stderr, "%s: -d and -V are mutually exclusive\n", argv[0]);
    return 1;
  }

  bool free_output_path = false;
  if (!decode && !verify && input_file_path != nullptr &&
      output_file_path == nullptr) {
    output_file_path =
      malloc(strlen(input_file_path) + sizeof(DEFAULT_FILENAME_EXTENSION));
    if (output_file_path == nullptr) {
      err(1, "malloc");
    }
    free_output_path = true;
    strcpy(output_file_path, input_file_path);
    strcat(output_file_path, DEFAULT_FILENAME_EXTENSION);
  }

  FILE* input_file = stdin;
  if (input_file_path != nullptr) {
    input_file = fopen(input_file_path, "rb");
    if (input_file == nullptr) {
      err(1, "could not open input file '%s' for reading", input_file_path);
    }
  }

  FILE* output_file = stdout;
  if (!verify && output_file_path != nullptr) {
    output_file = fopen(output_file_path, "wb");
    if (output_file == nullptr) {
      if (input_file_path != nullptr) {
        fclose(input_file);
      }
      err(1, "could not open output file '%s' for writing", output_file_path);
    }
  }

  int status = 0;
  if (verify) {
    status = verify_stream(input_file);
  } else if (decode) {
    status = decode_stream(input_file, output_file);
  } else {
    status = encode_stream(input_file, output_file);
  }

  if (input_file_path != nullptr && fclose(input_file) != 0 && status == 0) {
    warn("error closing input file");
    status = 1;
  }
  if (!verify && output_file_path != nullptr && fclose(output_file) != 0 &&
      status == 0) {
    warn("error closing output file");
    status = 1;
  } else if (!verify && output_file_path == nullptr &&
             fflush(output_file) != 0 && status == 0) {
    warn("error flushing output");
    status = 1;
  }
  if (free_output_path) {
    free(output_file_path);
  }

  return status;
}
