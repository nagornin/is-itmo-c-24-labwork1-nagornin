#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "args.h"
#include "args_errors.h"
#include "file_errors.h"
#include "input.h"

enum ExitCode {
  kExitCodeSuccess = 0,
  kExitCodeErrorArgs = 1,
  kExitCodeErrorInputFile = 2,
  kExitCodeErrorOutputFile = 3,
  kExitCodeErrorSameFileIo = 4,
  kExitCodeErrorAlloc = 5
};

int main(int argc, char **argv) {
  struct Args args;
  const char *err_opt = NULL;
  size_t err_opt_prefix_end;

  enum ParseArgsResult res = parse_args(&args, argc, (const char **)argv,
                                        &err_opt, &err_opt_prefix_end);

  if (res != kArgsSuccess) {
    print_args_error_msg(stderr, res, argv[0], err_opt, err_opt_prefix_end);

    return kExitCodeErrorArgs;
  }

  if (args.output != NULL && args.logs != NULL && !args.allow_same_file_io) {
    struct stat input_stat, output_stat;

    // `stat` errors are ignored
    if (!stat(args.logs, &input_stat) && !stat(args.output, &output_stat) &&
        input_stat.st_ino == output_stat.st_ino &&
        input_stat.st_dev == output_stat.st_dev) {
      print_same_file_io_warn_msg(stderr, argv[0]);

      return kExitCodeErrorSameFileIo;
    }
  }

  int input_fd;

  if (args.logs == NULL) {
    input_fd = STDIN_FILENO;
  } else {
    input_fd = open(args.logs, O_RDONLY);

    if (input_fd == -1) {
      print_read_file_error_msg(stderr, argv[0], errno, args.logs);

      return kExitCodeErrorInputFile;
    }
  }

  FILE *output = NULL;

  if (args.output != NULL) {
    output = fopen(args.output, args.append ? "a" : "w");

    if (output == NULL) {
      print_write_file_error_msg(stderr, argv[0], errno, args.logs);

      return kExitCodeErrorOutputFile;
    }
  }

  const struct ProcessInputParams params = {.print = args.print,
                                            .stats = args.stats,
                                            .window = args.window,
                                            .from = args.from,
                                            .to = args.to};

  switch (process_input(&params, input_fd, output)) {
    case kProcessInputSuccess:
      return kExitCodeSuccess;
    case kProcessInputErrorOutputWriteFailed:
      fprintf(stderr, "%s: failed to write to '%s': %s\n", argv[0], args.output,
              strerror(errno));

      return kExitCodeErrorOutputFile;
    case kProcessInputErrorStdoutWriteFailed:
      fprintf(stderr, "%s: failed to write to standard output: %s\n", argv[0],
              strerror(errno));

      return kExitCodeErrorOutputFile;
    case kProcessInputErrorAllocFailed:
      fprintf(stderr, "%s: memory allocation failed: %s\n", argv[0],
              strerror(errno));

      return kExitCodeErrorAlloc;
    case kProcessInputErrorInputReadFailed:
      fprintf(stderr, "%s: failed to read from '%s': %s\n", argv[0], args.logs,
              strerror(errno));

      return kExitCodeErrorInputFile;
  }
}
