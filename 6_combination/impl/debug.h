#include <stdio.h> // IWYU pragma: keep

#ifdef DEBUG

#if DEBUG_PRINT_FUNC
#define DEBUG_FORMAT "%s:%d @%s: "
#define DEBUG_MESSAGE_ARGUMENTS __FILE__, __LINE__, __func__
#else
#define DEBUG_FORMAT "%s:%d: "
#define DEBUG_MESSAGE_ARGUMENTS __FILE__, __LINE__
#endif /* DEBUG_PRINT_FUNC */

#define debug_printf(format, ...)                                              \
  fprintf(stderr,                                                              \
          DEBUG_FORMAT format,                                                 \
          DEBUG_MESSAGE_ARGUMENTS __VA_OPT__(, ) __VA_ARGS__)
#define debug_printf_continue(format, ...)                                     \
  fprintf(stderr, format __VA_OPT__(, ) __VA_ARGS__)

#else

#undef debug_printf
#define debug_printf(...)
#undef debug_printf_continue
#define debug_printf_continue(...)

#endif /* DEBUG */
