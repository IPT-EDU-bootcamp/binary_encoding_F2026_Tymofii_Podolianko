#include "huffman.h"
#include "bit_stream.h"
#include <alloca.h>
#include <assert.h>
#include <err.h>
#include <getopt.h>
#include <iso646.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#if DEBUG
#include <ctype.h>
#endif

#define DEFAULT_FILENAME_EXTENSION ".huffman"
#define DETAILED_USAGE                                                         \
  "Usage: %s [OPTION]...\n"                                                    \
  "Huffman compress and decompress.\n"                                         \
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
  "  -h, --help\n"                                                             \
  "         show this usage message\n"

enum status
{
  ok = 0,
  not_ok,
};

typedef struct PQEntry
{
  uint32_t value;
  uint16_t node_pool_idx : 9, never : 1;
  uint8_t pq_next_idx;
} PQEntry;

typedef struct EncoderTreeNode
{
  uint16_t parent : 9, right : 1, never : 1;
} EncoderTreeNode;

typedef struct EncoderMapEntry
{
  uint8_t bits;
  bool never;
  uint8_t encoded[];
} EncoderMapEntry;

typedef struct DecoderTreeNode
{
  uint16_t left : 9, right : 9;
  bool left_encodes_bytes : 1, right_encodes_bytes : 1;
} DecoderTreeNode;

typedef struct DecoderPQEntry
{
  uint32_t value;
  uint16_t node_pool_idx_or_byte : 9;
  bool encodes_byte : 1;
  uint8_t pq_next_idx;
} DecoderPQEntry;

typedef struct DecoderTree
{
  uint8_t root_node_idx;
  DecoderTreeNode nodes[255];
} DecoderTree;

typedef struct DecoderConfiguration
{
  DecoderTree decoder_tree;
  uint32_t decode_bytes;
} DecoderConfiguration;

static int
compar_pq_entry_asc(const void* left, const void* right)
{
  const auto lval = ((const PQEntry*)left)->value;
  const auto rval = ((const PQEntry*)right)->value;
  return lval < rval ? -1 : (lval == rval ? 0 : 1);
}

#if TABLE_ENCODING == DECODER_TREE_FROM_ENCODER_MAP
static enum status
write_decoder_configuration(struct BitStream* out_stream,
                            EncoderMapEntry* const encoder_map[256],
                            uint32_t decode_bytes)
{
  if (sizeof(decode_bytes) * UINT8_WIDTH !=
      WriteBitSequence(
        out_stream, (void*)&decode_bytes, sizeof(decode_bytes) * UINT8_WIDTH))
    return not_ok;

  for (int byte = 0; byte < 256; byte++) {
    const uint8_t value_size =
      encoder_map[byte]->never ? 0 : encoder_map[byte]->bits;
    const auto write_size = sizeof(value_size) * UINT8_WIDTH;
    if (write_size !=
        WriteBitSequence(out_stream, (void*)&value_size, write_size))
      return not_ok;
  }

#if DEBUG
  size_t total_bits = 0;
#endif
  for (int byte = 0; byte < 256; byte++) {
    if (encoder_map[byte]->never)
      continue;
    const auto write_size = encoder_map[byte]->bits;
#if DEBUG
    total_bits += write_size;
#endif
    if (write_size !=
        WriteBitSequence(out_stream, encoder_map[byte]->encoded, write_size))
      return not_ok;
  }

#if DEBUG
  fprintf(stderr,
          "Decoder configuration takes %lu + %u + %lu = %lu bytes\n",
          sizeof(decode_bytes),
          UINT8_MAX + 1,
          total_bits / UINT8_WIDTH,
          (sizeof(decode_bytes) + UINT8_MAX + 1 + total_bits / UINT8_WIDTH));
#endif

  return ok;
}

static enum status
read_decoder_tree(struct BitStream* in_stream, DecoderTree* decoder_tree)
{
  const uint8_t root_node_idx = 0;
  uint16_t uninit_node_idx = 1;

  uint8_t encoded_length[256] = {};

  const auto encoded_length_length = sizeof(encoded_length) * UINT8_WIDTH;
  if (encoded_length_length !=
      ReadBitSequence(in_stream, encoded_length, encoded_length_length))
    return not_ok;

  DecoderTreeNode* tree_node_pool = decoder_tree->nodes;
  memset(decoder_tree->nodes, 0, sizeof(decoder_tree->nodes));

  for (int byte = 0; byte < 256; byte++) {
    uint8_t node_idx = root_node_idx;
    uint8_t right = 0;

    const auto encoded_value_length = encoded_length[byte];
    if (0 == encoded_value_length) {
#if DEBUG
      fprintf(stderr, "Byte %hhx not coded\n", byte);
#endif
      continue;
    }

    for (int code_bit_idx = 0; code_bit_idx < encoded_value_length - 1;
         code_bit_idx++) {

      if (1 != ReadBitSequence(in_stream, &right, 1))
        return not_ok;

      if (right) {
        assert(!tree_node_pool[node_idx].right_encodes_bytes);

        if (tree_node_pool[node_idx].right) {
          node_idx = tree_node_pool[node_idx].right;
        } else {
          assert(uninit_node_idx < sizeof(decoder_tree->nodes));
          const uint8_t new_node_idx = uninit_node_idx++;
          tree_node_pool[node_idx].right = new_node_idx;
          node_idx = new_node_idx;
        }

      } else {
        assert(!tree_node_pool[node_idx].left_encodes_bytes);

        if (tree_node_pool[node_idx].left) {
          node_idx = tree_node_pool[node_idx].left;
        } else {
          assert(uninit_node_idx < sizeof(decoder_tree->nodes));
          const uint8_t new_node_idx = uninit_node_idx++;
          tree_node_pool[node_idx].left = new_node_idx;
          node_idx = new_node_idx;
        }
      }
    }

    if (1 != ReadBitSequence(in_stream, &right, 1))
      return not_ok;

    if (right) {
      tree_node_pool[node_idx].right = byte;
      tree_node_pool[node_idx].right_encodes_bytes = true;
    } else {
      tree_node_pool[node_idx].left = byte;
      tree_node_pool[node_idx].left_encodes_bytes = true;
    }
  }

  decoder_tree->root_node_idx = root_node_idx;

  return ok;
}

static enum status
decoder_read_configuration(struct BitStream* in_stream,
                           DecoderConfiguration* decoder_configuration)
{

  uint32_t decode_bytes;
  if (sizeof(decode_bytes) * UINT8_WIDTH !=
      ReadBitSequence(
        in_stream, (void*)&decode_bytes, sizeof(decode_bytes) * UINT8_WIDTH))
    return not_ok;
  decoder_configuration->decode_bytes = decode_bytes;
  return read_decoder_tree(in_stream, &decoder_configuration->decoder_tree);
}

#elif TABLE_ENCODING == DECODER_TREE_FROM_COUNTERS

static enum status
decoder_read_configuration(struct BitStream* in_stream,
                           DecoderConfiguration* decoder_configuration)
{
  DecoderTree* decoder_tree = &decoder_configuration->decoder_tree;
  DecoderPQEntry pq_state[256] = {};
  for (int i = 0; i < 256; i++) {
    if (sizeof(pq_state[i].value) * UINT8_WIDTH !=
        ReadBitSequence(in_stream,
                        (void*)&pq_state[i].value,
                        sizeof(pq_state[i].value) * UINT8_WIDTH))
      return not_ok;
    pq_state[i].node_pool_idx_or_byte = i;
    pq_state[i].encodes_byte = true;
  }

  int tree_node_pool_next_idx = 0;

  // initialized priority queue by sorting 256 slots by counter value...
  qsort(pq_state,
        sizeof(pq_state) / sizeof(*pq_state),
        sizeof(*pq_state),
        &compar_pq_entry_asc);
  // ... and linking now-ordered slots
  int pq_size = sizeof(pq_state) / sizeof(*pq_state);
  for (int i = 0; i < pq_size - 1; i++)
    pq_state[i].pq_next_idx = i + 1;

  uint8_t pq_head = 0; // slot with smallest counter value

  memset(decoder_tree->nodes, 0, sizeof(decoder_tree->nodes));
  const auto node_pool_size = sizeof(decoder_tree->nodes);
  DecoderTreeNode* tree_node_pool = decoder_tree->nodes;

  while (pq_size > 1) {
    assert(tree_node_pool_next_idx < node_pool_size / sizeof(*tree_node_pool));

    const auto first_pq_entry = pq_state[pq_head];
    const auto second_pq_entry = pq_state[first_pq_entry.pq_next_idx];
    const auto second_pq_entry_idx = first_pq_entry.pq_next_idx;
    const auto new_parent_node_idx = tree_node_pool_next_idx;

    tree_node_pool[new_parent_node_idx] = (DecoderTreeNode){
      .left = first_pq_entry.node_pool_idx_or_byte,
      .left_encodes_bytes = first_pq_entry.encodes_byte,
      .right = second_pq_entry.node_pool_idx_or_byte,
      .right_encodes_bytes = second_pq_entry.encodes_byte,
    };

    uint32_t new_entry_value = first_pq_entry.value + second_pq_entry.value;

    auto new_entry_previous_idx = second_pq_entry_idx;
    auto new_entry_next_idx = second_pq_entry.pq_next_idx;
    while (new_entry_value > pq_state[new_entry_next_idx].value &&
           new_entry_next_idx != 0) {
      new_entry_previous_idx = new_entry_next_idx;
      new_entry_next_idx = pq_state[new_entry_next_idx].pq_next_idx;
    }

    DecoderPQEntry new_entry = {
      .node_pool_idx_or_byte = new_parent_node_idx,
      .encodes_byte = false,
      .pq_next_idx = new_entry_next_idx,
      .value = new_entry_value,
    };

    const auto maybe_third_pq_entry_idx = second_pq_entry.pq_next_idx;
    if (new_entry.value > pq_state[maybe_third_pq_entry_idx].value &&
        maybe_third_pq_entry_idx != 0)
      pq_head = maybe_third_pq_entry_idx;
    else
      pq_head = second_pq_entry_idx;

    // proper new previous entry slot or same slot overwritten with new entry
    pq_state[new_entry_previous_idx].pq_next_idx = second_pq_entry_idx;
    pq_state[second_pq_entry_idx] = new_entry;

    pq_size -= 1;
    tree_node_pool_next_idx += 1;
  }

  assert(pq_size == 1);
  assert(!pq_state[pq_head].encodes_byte);
  assert(pq_state[pq_head].node_pool_idx_or_byte < 256);

  const uint8_t root_node_idx = pq_state[pq_head].node_pool_idx_or_byte;

  decoder_tree->root_node_idx = root_node_idx;
  decoder_configuration->decode_bytes = pq_state[pq_head].value;

  return ok;
}

#endif

static enum status
encode_file_to_bit_stream_map(FILE* const in_stream,
                              struct BitStream* const out_bit_stream,
                              EncoderMapEntry* const encoder_map[256])
{
  uint8_t byte;
#if DEBUG
  size_t total_bits = 0;
#endif
  while (1 == fread(&byte, 1, 1, in_stream)) {
    const auto encoder_entry = encoder_map[byte];
#if DEBUG
    total_bits += encoder_entry->bits;
#endif
    if (encoder_entry->bits != WriteBitSequence(out_bit_stream,
                                                encoder_entry->encoded,
                                                encoder_entry->bits))
      return not_ok;
  }
#if DEBUG
  fprintf(stderr, "Total bits: %lu\n", total_bits);
#endif
  return ok;
}

static enum status
encode_file_to_bitstream(FILE* in_stream, struct BitStream* out_bit_stream)
{
  EncoderTreeNode tree_node_pool[256 * 2 - 1] = {};
  PQEntry pq_state[256] = {};
  uint8_t byte;

  // count bytes in first 256 slots of the priority queue
  while (1 == fread(&byte, 1, 1, in_stream)) {
    pq_state[byte].value += 1;
  }

  if (!feof(in_stream) || ferror(in_stream)) {
    perror(__func__);
    return not_ok;
  }

  if (0 != fseek(in_stream, 0, SEEK_SET)) {
    perror(__func__);
    return not_ok;
  }

#if TABLE_ENCODING == DECODER_TREE_FROM_COUNTERS
  for (int i = 0; i < 256; i++) {
    if (sizeof(pq_state[i].value) * UINT8_WIDTH !=
        WriteBitSequence(out_bit_stream,
                         (void*)&pq_state[i].value,
                         sizeof(pq_state[i].value) * UINT8_WIDTH))
      return not_ok;
  }
#endif

  // initialize priority queue
  // with each of 256 initial entries pointing to refer to corresponding
  // first 256 tree_node_pool slots
  for (int i = 0; i < 256; i++) {
    pq_state[i].node_pool_idx = i;
    if (pq_state[i].value == 0)
      pq_state[i].never = true;
    else
      pq_state[i].never = false;
  }
  uint16_t tree_node_pool_next_idx = 256;

  // initialized priority queue by sorting 256 slots by counter value...
  qsort(pq_state,
        sizeof(pq_state) / sizeof(*pq_state),
        sizeof(*pq_state),
        &compar_pq_entry_asc);
  // ... and linking now-ordered slots
  int pq_size = sizeof(pq_state) / sizeof(*pq_state);
  for (int i = 0; i < pq_size - 1; i++)
    pq_state[i].pq_next_idx = i + 1;

  uint8_t pq_head = 0; // slot with smallest counter value

  // built a tree representation
  while (pq_size > 1) {
    assert(tree_node_pool_next_idx <
           sizeof(tree_node_pool) / sizeof(*tree_node_pool));

    // get two nodes with smallest counter values from pq
    const auto first_pq_entry = pq_state[pq_head];
    const auto second_pq_entry_idx = first_pq_entry.pq_next_idx;
    const auto second_pq_entry = pq_state[second_pq_entry_idx];
    const auto maybe_third_pq_entry_idx = second_pq_entry.pq_next_idx;

    const uint16_t left_node_idx = first_pq_entry.node_pool_idx;
    const uint16_t right_node_idx = second_pq_entry.node_pool_idx;

    // initialize child nodes to point to parent node
    tree_node_pool[left_node_idx] = (EncoderTreeNode){
      .parent = tree_node_pool_next_idx,
      .right = 0,
      .never = first_pq_entry.never,
    };

    tree_node_pool[right_node_idx] = (EncoderTreeNode){
      .parent = tree_node_pool_next_idx,
      .right = 1,
      .never = second_pq_entry.never,
    };

    uint32_t new_entry_value = first_pq_entry.value + second_pq_entry.value;

    auto new_entry_previous_idx = second_pq_entry_idx;
    auto new_entry_next_idx = maybe_third_pq_entry_idx;

    //  find which entry's place we are going to take
    while (new_entry_value > pq_state[new_entry_next_idx].value &&
           new_entry_next_idx != 0) {
      new_entry_previous_idx = new_entry_next_idx;
      new_entry_next_idx = pq_state[new_entry_next_idx].pq_next_idx;
    }

    PQEntry new_entry = {
      .node_pool_idx = tree_node_pool_next_idx,
      .pq_next_idx =
        new_entry_next_idx, // the next of the entry we are replacing
      .value = new_entry_value,
      .never = false,
    };

    // new node will take the place of second removed node
    pq_state[new_entry_previous_idx].pq_next_idx = first_pq_entry.pq_next_idx;

    if (new_entry.value > pq_state[maybe_third_pq_entry_idx].value &&
        maybe_third_pq_entry_idx != 0)
      pq_head = maybe_third_pq_entry_idx;
    else
      pq_head = second_pq_entry_idx;

    // add new entry by overwriting right removed node entry
    pq_state[second_pq_entry_idx] = new_entry;

    // update pq size
    pq_size -= 1;

    // update tree_node_pool_next_idx to use next slot
    tree_node_pool_next_idx += 1;
  }

#if DEBUG
  for (int i = 0; i < 256; i++) {
    auto node = tree_node_pool[i];
    fprintf(stderr, "%c / %02hhx: ", isprint(i) ? i : ' ', i);
    do {
      fprintf(stderr, "%d", node.right);
      node = tree_node_pool[node.parent];
    } while (node.parent != 0);
    fprintf(stderr, "\n");
  }
#endif

  // traverse the tree for each character
  // and rebuild the encoded value
  EncoderMapEntry* encoder_map[256];
  for (int i = 0; i < 256; i++) {
    auto node = tree_node_pool[i];
    // traverse first time to determine the number of bits
    // required to encode this byte and allocation size
    uint8_t encoded_length_bits = 0;
    do {
      assert(encoded_length_bits < 255);
      encoded_length_bits += 1;
      node = tree_node_pool[node.parent];
    } while (node.parent != 0);
    assert(encoded_length_bits > 0);

    const uint8_t encoded_buffer_size =
      (encoded_length_bits / 8) + (encoded_length_bits % 8 ? 1 : 0);

    EncoderMapEntry* const encoding_entry =
      alloca(sizeof(EncoderMapEntry) + encoded_buffer_size);
    encoding_entry->bits = encoded_length_bits;
    encoding_entry->never = tree_node_pool[i].never;

    encoder_map[i] = encoding_entry;

    // zero out uninitialized buffers
    memset(encoding_entry->encoded, 0, encoded_buffer_size);

    // build the encoded representation
    uint8_t bit_idx = encoded_length_bits - 1;
    uint16_t node_idx = i;
    // first 256 nodes in the pool
    // "by contract" correspond map to bytes by value
    do {
      EncoderTreeNode node = tree_node_pool[node_idx];
      encoding_entry->encoded[bit_idx / 8] |= (uint8_t)node.right
                                              << (bit_idx % 8);
      node_idx = node.parent;
      bit_idx -= 1;
    } while (node_idx != 0);
  }

  enum status status = ok;

  // a plain byte-to-encoding mapping, finally.
#if TABLE_ENCODING == DECODER_TREE_FROM_ENCODER_MAP
  status = write_decoder_configuration(
    out_bit_stream, encoder_map, pq_state[pq_head].value);
#endif

  if (status == ok) {
    status =
      encode_file_to_bit_stream_map(in_stream, out_bit_stream, encoder_map);
  }
  return status;
}

static enum status
decode_bitstream_to_file(struct BitStream* in_bit_stream,
                         FILE* out_stream,
                         DecoderConfiguration* decoder_configuration)
{
  const uint32_t expected_decoded_bytes = decoder_configuration->decode_bytes;
  const uint8_t root_node_idx =
    decoder_configuration->decoder_tree.root_node_idx;

  DecoderTreeNode* tree_node_pool = decoder_configuration->decoder_tree.nodes;

  auto current_node_idx = root_node_idx;
  size_t decoded_bytes = 0;
  bool right;

  while (1 == ReadBitSequence(in_bit_stream, (void*)&right, 1) &&
         decoded_bytes < expected_decoded_bytes) {
    const auto current_node = tree_node_pool[current_node_idx];
    uint8_t next;
    if (right) {
      next = current_node.right;
      if (!current_node.right_encodes_bytes) {
        current_node_idx = next;
        continue;
      }
    } else {
      next = current_node.left;
      if (!current_node.left_encodes_bytes) {
        current_node_idx = next;
        continue;
      }
    }
    if (1 != fwrite(&next, 1, 1, out_stream)) {
      warn(__func__);
      return not_ok;
    }
    current_node_idx = root_node_idx;
    decoded_bytes += 1;
  }
  return ok;
}

static struct option long_options[] = {
  { "decode", no_argument, NULL, 'd' },
  { "help", no_argument, NULL, 'h' },
  { "input-file", required_argument, NULL, 'i' },
  { "output-file", required_argument, NULL, 'o' },
  { NULL, 0, NULL, 0 }
};

static enum status
do_encode(const char* const input_file_path, const char* const output_file_path)
{

  FILE* input_file = stdin;
  struct BitStream output_stream;

  if (input_file_path)
    input_file = fopen(input_file_path, "rb");
  else {
    fprintf(stderr, "Provide the path to input file for encoding.\n");
    exit(1);
  }
  if (NULL == input_file)
    err(1, "could not open input file '%s' for reading", input_file_path);

  enum status status = ok;
  struct stat input_file_stat;

  if (fstat(input_file->_fileno, &input_file_stat)) {
    err(1, "could not stat input file");
  } else {
    if (input_file_stat.st_size > UINT32_MAX) {
      fprintf(stderr, "Input file is too big to process.");
      exit(1);
    }
  }

  if (output_file_path) {
    if (OpenBitStream(&output_stream, output_file_path, write))
      err(1,
          "could not open output file '%s' as a bit stream for writing",
          output_file_path);
  } else {
    // introducing enum members called "read" and "write" was a bad idea
    int fd;
    {
#include <unistd.h>
      fd = dup(STDOUT_FILENO);
    }
    if (OpenFdBitStream(&output_stream, fd, write))
      err(1, "could not open output stdout as a bit stream for writing");
  }

  status = encode_file_to_bitstream(input_file, &output_stream);

  CloseBitStream(&output_stream);

  if (fflush(input_file))
    warn("could not flush input file");
  if (fclose(input_file))
    warn(NULL);

  return status;
}
static enum status
do_decode(const char* const input_file_path, const char* const output_file_path)
{
  struct BitStream input_stream;
  int error = 0;

  FILE* output_file = stdout;

  if (output_file_path)
    output_file = fopen(output_file_path, "wb");
  if (NULL == output_file)
    err(1, "could not open output file '%s' for writing", output_file_path);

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

  enum status status;
  DecoderConfiguration decoder_configuration;
  status = decoder_read_configuration(&input_stream, &decoder_configuration);

  if (status != ok) {
    fprintf(stderr, "Could not read decoder configuration.");
  } else {
    status = decode_bitstream_to_file(
      &input_stream, output_file, &decoder_configuration);
    if (status != ok) {
      fprintf(stderr, "Could not read decode data.");
    }
  }

  CloseBitStream(&input_stream);
  if (fflush(output_file))
    warn("could not flush output file");
  if (fclose(output_file))
    warn(NULL);

  return status;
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
        fprintf(stderr, "Try '%s --help' for usage.\n", argv[0]);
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
    default:
      fprintf(stderr,
              "%1$s: extra arguments\n"
              "Try '%1$s --help' for usage.\n",
              argv[0]);
      return 1;
      break;
  }

  if (!decode && input_file_path != NULL && output_file_path == NULL) {
    output_file_path =
      malloc(strlen(input_file_path) + sizeof(DEFAULT_FILENAME_EXTENSION));
    strcpy(output_file_path, input_file_path);
    strcat(output_file_path, DEFAULT_FILENAME_EXTENSION);
  }

  enum status status;

  if (decode)
    status = do_decode(input_file_path, output_file_path);
  else
    status = do_encode(input_file_path, output_file_path);

  return ok != status;
}
