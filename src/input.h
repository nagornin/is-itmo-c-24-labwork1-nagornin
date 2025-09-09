#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

enum ProcessInputResult {
  kProcessInputSuccess,
  kProcessInputErrorOutputWriteFailed,
  kProcessInputErrorStdoutWriteFailed,
  kProcessInputErrorAllocFailed,
  kProcessInputErrorInputReadFailed
};

struct ProcessInputParams {
  bool print;
  uint32_t stats;
  uint32_t window;
  int64_t from;
  int64_t to;
};

enum ProcessInputResult process_input(const struct ProcessInputParams *params,
                                      int input_fd, FILE *output);
