#include <stdio.h>
#include <string.h>

#include "args.h"

void print_args_error_msg(FILE *stream, enum ParseArgsResult res,
                          const char *prog_name, const char *err_opt,
                          size_t err_opt_prefix_end) {
  if (err_opt != NULL && !err_opt_prefix_end) {
    err_opt_prefix_end = strlen(err_opt);
  }

  switch (res) {
    case kArgsSuccess:
      break;
    case kArgsErrorArgMissing:
      fprintf(stream, "%s: option '%.*s' requires an argument\n", prog_name,
              (int)err_opt_prefix_end, err_opt);

      break;
    case kArgsErrorArgOutOfRange:
      fprintf(stream, "%s: argument for option '%.*s' is out of range\n",
              prog_name, (int)err_opt_prefix_end, err_opt);

      break;
    case kArgsErrorArgInvalid:
      fprintf(stream, "%s: argument for option '%.*s' is invalid\n", prog_name,
              (int)err_opt_prefix_end, err_opt);

      break;
    case kArgsErrorUnknownOpt:
      fprintf(stream, "%s: unrecognized option '%.*s'\n", prog_name,
              (int)err_opt_prefix_end, err_opt);

      break;
    case kArgsErrorArgNotAllowed:
      fprintf(stream, "%s: option '%.*s' doesn't allow an argument\n",
              prog_name, (int)err_opt_prefix_end, err_opt);

      break;
    case kArgsErrorTimeRangeInvalid:
      fprintf(stream, "%s: invalid time range specified\n", prog_name);

      break;
  }
}
