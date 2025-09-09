#include <stdio.h>

void print_read_file_error_msg(FILE *stream, const char *prog_name, int err,
                               const char *file_name);

void print_write_file_error_msg(FILE *stream, const char *prog_name, int err,
                                const char *file_name);

void print_same_file_io_warn_msg(FILE *stream, const char *prog_name);
