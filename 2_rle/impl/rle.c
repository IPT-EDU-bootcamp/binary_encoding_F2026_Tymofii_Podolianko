#include <assert.h>
#include <err.h>
#include <getopt.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DEFAULT_FILENAME_EXTENSION ".rle"
#define SMARTER_ENCODE_COPY_REPEAT_THRESHOLD 3
#define DETAILED_USAGE                                                         \
  "Usage: %s [OPTION]... [INPUT FILE] [OUTPUT FILE]\n"                         \
  "RLE compress or decompress INPUT FILE into OUTPUT FILE.\n"                  \
  "\n"                                                                         \
  "Input and output files can also be provided as options.\n"                  \
  "In such case corresponding positional arguments must not be present.\n"     \
  "  -d, --decode\n"                                                           \
  "         decode data\n"                                                     \
  "  -i, --input-file=FILE\n"                                                  \
  "         input data from PATH\n"                                            \
  "         Mutually exclusive with positional argument 1.\n"                  \
  "         (default: read from stdin)\n"                                      \
  "  -o, --output-file=FILE\n"                                                 \
  "         output data to PATH. \n"                                           \
  "         Mutually exclusive with positional argument 2.\n"                  \
  "         (default: write to stdout;\n"                                      \
  "         \"<input-file>" DEFAULT_FILENAME_EXTENSION                         \
  "\" if encoding and input file specified)\n"                                 \
  "  -h, --help\n"                                                             \
  "         show this usage message\n"
#define RUN_MAX_LENGTH 129

enum status
{
  ok = 0,
  not_ok
};

enum encode_mode
{
  copy = 0,
  repeat = 1,
};

static struct option long_options[] = {
  { "decode", no_argument, NULL, 'd' },
  { "help", no_argument, NULL, 'h' },
  { "input-file", required_argument, NULL, 'i' },
  { "output-file", required_argument, NULL, 'o' },
  { NULL, 0, NULL, 0 }
};

static uint8_t
repeat_header(size_t run_length)
{
  assert(run_length >= 2 && run_length <= RUN_MAX_LENGTH);
  return 0b10000000 | (uint8_t)(run_length - 2);
}

static uint8_t
copy_header(size_t run_length)
{
  assert(run_length >= 1 && run_length <= RUN_MAX_LENGTH - 1);
  return (uint8_t)(run_length - 1);
}

static size_t
stream_shift_buffer(FILE* stream,
                    size_t length,
                    uint8_t buffer[length],
                    size_t count)
{
  assert(length >= count);
  const size_t moved = length - count;
  memmove(buffer, &buffer[count], moved);
  return fread(&buffer[moved], 1, count, stream);
}

/// @brief Find the start index of a sequence of repeated bytes at least
/// @p count bytes long.
///
/// @param count minimum length of repeated bytes sequence to find.
/// @return sequence start index inside @p buffer
///     or \c (size_t)-1 if no matching sequence is inside @p buffer.
static size_t
find_count_repeated(size_t length, uint8_t buffer[length], size_t count)
{
  size_t mark = 0;
  size_t element_repeated_count = 1;
  for (size_t i = 1; i < length && element_repeated_count < count; i++) {
    if (buffer[mark] == buffer[i]) {
      element_repeated_count++;
    } else {
      mark = i;
      element_repeated_count = 1;
    }
  }
  if (element_repeated_count < count)
    return -1;
  return mark;
}

static size_t
find_repeated_length(size_t length, uint8_t buffer[length])
{
  size_t i = 0;
  while (i < length && buffer[i] == buffer[0])
    i++;
  return i;
}

static enum status
encode_to(FILE* out_stream,
          enum encode_mode encode_mode,
          size_t length,
          uint8_t buffer[length])
{
  switch (encode_mode) {
    case copy:
      uint8_t copy = copy_header(length);
      if (1 != fwrite(&copy, sizeof(copy), 1, out_stream)) {
        warn(NULL);
        return not_ok;
      }
      if (1 != fwrite(buffer, length, 1, out_stream)) {
        warn(NULL);
        return not_ok;
      }
      break;
    case repeat:
      uint8_t repeat[] = { repeat_header(length), buffer[0] };
      if (1 != fwrite(repeat, sizeof(repeat), 1, out_stream)) {
        warn(NULL);
        return not_ok;
      }
      break;
  }
  return ok;
}

static enum status
smarter_endcode(FILE* in_stream, FILE* out_stream)
{
  uint8_t buffer[RUN_MAX_LENGTH];
  size_t buffered_length =
    stream_shift_buffer(in_stream, sizeof(buffer), buffer, sizeof(buffer));
  while (buffered_length > 0) {
    size_t encode_length;
    enum encode_mode run_encode_mode;

    size_t repeating_bytes_start = find_count_repeated(
      buffered_length, buffer, SMARTER_ENCODE_COPY_REPEAT_THRESHOLD);
    if (0 == repeating_bytes_start) {
      run_encode_mode = repeat;
      encode_length = find_repeated_length(buffered_length, buffer);
    } else {
      run_encode_mode = copy;
      encode_length = ((size_t)-1 == repeating_bytes_start)
                        ? buffered_length
                        : repeating_bytes_start;
      if (encode_length > RUN_MAX_LENGTH - 1)
        encode_length = RUN_MAX_LENGTH - 1;
    }

    if (encode_to(out_stream, run_encode_mode, encode_length, buffer) != ok)
      return not_ok;

    buffered_length +=
      stream_shift_buffer(in_stream, sizeof(buffer), buffer, encode_length);
    buffered_length -= encode_length;
  }
  return ok;
}

static enum status
encode_file_to_file(FILE* in_stream, FILE* out_stream)
{
  return smarter_endcode(in_stream, out_stream);
}

static enum status
decode_file_to_file(FILE* in_stream, FILE* out_stream)
{
  uint8_t header;
  uint8_t run[RUN_MAX_LENGTH];
  while (1 == fread(&header, sizeof(header), 1, in_stream)) {
    if (header & 0b10000000) {
      /* repeat */
      size_t run_length = (size_t)(header & 0b01111111) + 2;
      assert(run_length <= sizeof(run));
      uint8_t element;
      if (1 != fread(&element, sizeof(element), 1, in_stream)) {
        fprintf(stderr, "Could not read run element\n");
        return not_ok;
      }
      while (run_length--) {
        if (1 != fwrite(&element, sizeof(element), 1, out_stream)) {
          fprintf(stderr, "Could not write repeat run\n");
          return not_ok;
        }
      }
    } else {
      /* copy */
      size_t run_length = (size_t)(header & 0b01111111) + 1;
      assert(run_length <= sizeof(run));
      if (run_length != fread(run, 1, run_length, in_stream)) {
        fprintf(stderr, "Could not read run\n");
        return not_ok;
      }
      if (run_length != fwrite(run, 1, run_length, out_stream)) {
        fprintf(stderr, "Could not write run\n");
        return not_ok;
      }
    }
  }
  if (ferror(in_stream)) {
    perror(NULL);
    return not_ok;
  }
  return ok;
}

int
main(int argc, char* argv[])
{
  bool decode = false;
  char* input_file_path = NULL;
  char* output_file_path = NULL;

  int option = 0;

  while (-1 !=
         (option = getopt_long(argc, argv, "hdi:o:", long_options, NULL))) {
    switch (option) {
      case 'h':
        printf(DETAILED_USAGE, argv[0]);
        return 0;
        break;
      case '?':
        printf("Try '%s --help' for usage.\n", argv[0]);
        return 1;
        break;
      case 'd':
        decode = true;
        break;
      case 'i':
        input_file_path = optarg;
        break;
      case 'o':
        output_file_path = optarg;
        break;
    }
  };

  switch (argc - optind) {
    case 0:
      break;
    case 1:
      if (input_file_path == NULL) {
        input_file_path = argv[optind];
        break;
      } else
        goto extra;
      break;
    case 2:
      if (input_file_path == NULL && output_file_path == NULL) {
        input_file_path = argv[optind];
        output_file_path = argv[optind + 1];
        break;
      } else
        goto extra;
      break;
    extra:
    default:
      fprintf(stderr, "%s: extra arguments\n", argv[0]);
      printf("Try '%s --help' for usage.\n", argv[0]);
      return 1;
      break;
  }

  if (!decode && input_file_path != NULL && output_file_path == NULL) {
    output_file_path =
      malloc(strlen(input_file_path) + sizeof(DEFAULT_FILENAME_EXTENSION));
    strcpy(output_file_path, input_file_path);
    strcat(output_file_path, DEFAULT_FILENAME_EXTENSION);
  }

  FILE* input_file = stdin;
  FILE* output_file = stdout;

  if (input_file_path)
    input_file = fopen(input_file_path, "rb");
  if (NULL == input_file)
    err(1, "could not open input file '%s' for reading", input_file_path);
  if (setvbuf(input_file, NULL, _IONBF, 0))
    err(1, NULL);

  if (output_file_path)
    output_file = fopen(output_file_path, "wb");
  if (NULL == output_file)
    err(1, "could not open output file '%s' for writing", output_file_path);
  if (setvbuf(output_file, NULL, _IONBF, 0))
    err(1, NULL);

  enum status status;

  if (decode)
    status = decode_file_to_file(input_file, output_file);
  else
    status = encode_file_to_file(input_file, output_file);

  if (fflush(output_file))
    err(1, "could not flush output file");
  if (fclose(output_file))
    warn(NULL);
  if (fclose(input_file))
    warn(NULL);
  if (ok != status) {
    fprintf(stderr, "Operation was not successful.\n");
    return 1;
  }

  return 0;
}
