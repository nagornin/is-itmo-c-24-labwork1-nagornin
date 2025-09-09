#include <stdio.h>

#include "args.h"

void print_args_error_msg(FILE *stream, enum ParseArgsResult res,
                          const char *prog_name, const char *err_opt,
                          size_t err_opt_prefix_end);
