#include <stdio.h>
#include <string.h>

void print_read_file_error_msg(FILE *stream, const char *prog_name, int err,
                               const char *file_name) {
  fprintf(stream, "%s: cannot open '%s' for reading: %s\n", prog_name,
          file_name, strerror(err));
}

void print_write_file_error_msg(FILE *stream, const char *prog_name, int err,
                                const char *file_name) {
  fprintf(stream, "%s: cannot open '%s' for writing: %s\n", prog_name,
          file_name, strerror(err));
}

void print_same_file_io_warn_msg(FILE *stream, const char *prog_name) {
  fprintf(stream,
          "%s: input and output point to the same file, "
          "this is likely a mistake\n"
          "%s: use -x/--allow-same-file-io to skip this check\n",
          prog_name, prog_name);
}
