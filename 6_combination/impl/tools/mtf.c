#include "mtf_tstream.h"
#include "tstream.h"
#include <alloca.h>
#include <assert.h>
#include <errno.h>
#include <error.h>
#include <stdio.h>

#define BUFFER_SIZE 128

int
main(int argc, char* argv[])
{
  TStream* reader;
  TStream* writer;

  assert(argc == 3);

  if (tstream_open(&reader, argv[1], TSTREAM_MODE_READ))
    error(1, errno, "Can't open input file");

  if (tstream_open(&writer, argv[2], TSTREAM_MODE_WRITE))
    error(1, errno, "Can't open output file");

  TStream* mtf_transform_stream;
  uint8_t* buffer = alloca(BUFFER_SIZE);
  if (mtf_tstream_from_read_stream(
        &mtf_transform_stream, reader, BUFFER_SIZE, buffer))
    error(1, errno, "Can't construct MTF TStream");

  uint8_t transfer_buffer[13] = {};
  size_t read = 0;
  while ((read = tstream_read(
            mtf_transform_stream, sizeof(transfer_buffer), transfer_buffer)))
    tstream_write(writer, read, transfer_buffer);
  tstream_close(mtf_transform_stream);
  tstream_close(reader);
}
