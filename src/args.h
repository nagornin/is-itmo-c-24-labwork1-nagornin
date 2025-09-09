#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

struct Args {
  const char *output;
  bool print;
  uint32_t stats;
  uint32_t window;
  int64_t from;
  int64_t to;
  const char *logs;
  bool allow_same_file_io;
  bool append;
};

enum ParseArgsResult {
  kArgsSuccess,
  kArgsErrorArgMissing,
  kArgsErrorArgOutOfRange,
  kArgsErrorArgInvalid,
  kArgsErrorUnknownOpt,
  kArgsErrorArgNotAllowed,
  kArgsErrorTimeRangeInvalid
};

enum ParseArgsResult parse_args(struct Args *dest, int argc, const char **argv,
                                const char **err_opt,
                                size_t *err_opt_prefix_end);
