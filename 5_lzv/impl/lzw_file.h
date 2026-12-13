#include <stddef.h>

typedef struct
{
  size_t dictionary_size_limit;
  bool bwt;
  bool mtf;
} LZWFileHeader;
