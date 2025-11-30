#pragma once

#define _fatal_error_if(cond, fmt, ...)                                        \
  do {                                                                         \
    if (cond) {                                                                \
      fprintf(stderr, fmt, __VA_ARGS__);                                       \
      fprintf(stderr, "\n");                                                   \
      exit(EXIT_FAILURE);                                                      \
    }                                                                          \
  } while (false)
