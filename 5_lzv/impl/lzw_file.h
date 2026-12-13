#ifndef LZW_FILE_H
#define LZW_FILE_H

#include <stddef.h>

typedef struct
{
  size_t dictionary_size_limit;
  bool bwt;
  bool mtf;
  bool rs;
} LZWFileHeader;

#endif
