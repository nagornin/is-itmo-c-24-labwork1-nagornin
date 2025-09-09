#include "args.h"

#include <errno.h>
#include <inttypes.h>
#include <stdbool.h>
#include <string.h>

const char *OPTIONS[][2] = {{"o", "output"},
                            {"p", "print"},
                            {"s", "stats"},
                            {"w", "window"},
                            {"f", "from"},
                            {"t", "to"},
                            {"x", "allow-same-file-io"},
                            {"a", "append"}};

enum GetOptResult {
  kGetOptSuccess,
  kGetOptErrorNotOption,
  kGetOptErrorUnknown
};

enum AssignOptResult {
  kAssignOptSuccess,
  kAssignOptErrorArgMissing,
  kAssignOptErrorArgOutOfRange,
  kAssignOptErrorArgInvalid,
  kAssignOptErrorArgNotAllowed
};

enum ParseNumArgResult {
  kParseNumArgSuccess,
  kAssignNumArgErrorOutOfRange,
  kParseNumArgErrorInvalid
};

static void args_assign_defaults(struct Args *args) {
  args->output = NULL;
  args->print = false;
  args->stats = 10;
  args->window = 0;
  args->from = INT64_MIN;
  args->to = INT64_MAX;
  args->logs = NULL;
  args->append = false;
}

static const char *try_parse_short_opt(const char *arg, const char **value) {
  for (int i = 0; i < (int)(sizeof(OPTIONS) / sizeof(OPTIONS[0])); i++) {
    const char *short_opt_name = OPTIONS[i][0];

    if (*short_opt_name != arg[1]) {
      continue;
    }

    if (arg[2]) {
      *value = &arg[2];
    }

    return short_opt_name;
  }

  return NULL;
}

static const char *try_parse_long_opt(const char *arg, const char **value,
                                      size_t *prefix_end) {
  for (int i = 0; i < (int)(sizeof(OPTIONS) / sizeof(OPTIONS[0])); i++) {
    char *start = strchr(&arg[2], '=');
    const char *short_opt_name = OPTIONS[i][0];
    const char *long_opt_name = OPTIONS[i][1];

    if (start == NULL) {
      if (strcmp(&arg[2], long_opt_name)) {
        continue;
      }

      *prefix_end = strlen(arg);
      return short_opt_name == NULL ? long_opt_name : short_opt_name;
    }

    size_t opt_len = strlen(long_opt_name);
    size_t prefix_len = (size_t)start - (size_t)&arg[2];
    size_t cmp_len = opt_len > prefix_len ? opt_len : prefix_len;

    if (strncmp(&arg[2], long_opt_name, cmp_len)) {
      continue;
    }

    *value = &start[1];
    *prefix_end = (size_t)start - (size_t)arg;

    return short_opt_name == NULL ? long_opt_name : short_opt_name;
  }

  return NULL;
}

static enum GetOptResult get_opt(const char *arg, const char **name,
                                 const char **value, size_t *prefix_end) {
  if (arg[0] != '-') {
    return kGetOptErrorNotOption;
  }

  if (arg[1] == '-') {
    const char *tmp = try_parse_long_opt(arg, value, prefix_end);

    if (tmp != NULL) {
      *name = tmp;

      return kGetOptSuccess;
    }
  } else if (!arg[1]) {
    return kGetOptErrorNotOption;
  } else {
    const char *tmp = try_parse_short_opt(arg, value);

    if (tmp != NULL) {
      *name = tmp;
      // Short options are always 2 characters long (combining short
      // options is not supported)
      *prefix_end = 2;

      return kGetOptSuccess;
    }
  }

  return kGetOptErrorUnknown;
}

static void get_opt_arg(int argc, const char **argv, int *opt_index,
                        const char **value) {
  if (*value != NULL) {
    return;
  }

  if (*opt_index < argc - 1) {
    (*opt_index)++;
    *value = argv[*opt_index];
  }
}

// Must be called immediately after a strto* function
static enum ParseNumArgResult check_num_arg_error(const char *endptr) {
  if (*endptr) {
    return kParseNumArgErrorInvalid;
  }

  if (!errno) {
    return kParseNumArgSuccess;
  }

  switch (errno) {
    case ERANGE:
      return kAssignNumArgErrorOutOfRange;
    default:
      return kParseNumArgErrorInvalid;
  }
}

static enum ParseNumArgResult parse_uint32_arg(const char *arg,
                                               uint32_t *value) {
  errno = 0;
  // If no conversion can be performed, errno is unchanged, but endptr will
  // point to the first invalid character, or, if the conversion was
  // successful, to '\0'
  const char *endptr = NULL;
  uintmax_t num = strtoumax(arg, (char **)&endptr, 10);
  enum ParseNumArgResult res = check_num_arg_error(endptr);

  if (res != kParseNumArgSuccess) {
    return res;
  }

  if (strchr(arg, '-') != NULL || num > UINT32_MAX) {
    return kAssignNumArgErrorOutOfRange;
  }

  *value = (uint32_t)num;

  return kParseNumArgSuccess;
}

static enum ParseNumArgResult parse_int64_arg(const char *arg, int64_t *value) {
  errno = 0;
  const char *endptr = NULL;
  intmax_t num = strtoimax(arg, (char **)&endptr, 10);
  enum ParseNumArgResult res = check_num_arg_error(endptr);

  if (res != kParseNumArgSuccess) {
    return res;
  }

  if (num < INT64_MIN || num > INT64_MAX) {
    return kAssignNumArgErrorOutOfRange;
  }

  *value = (int64_t)num;

  return kParseNumArgSuccess;
}

static enum AssignOptResult assign_opt(struct Args *args, int argc,
                                       const char **argv, int *opt_index,
                                       const char *name, const char **value) {
  switch (name[0]) {
    // Fallthrough for any options that need an argument
    case 'o':
    case 's':
    case 'w':
    case 'f':
    case 't':
      get_opt_arg(argc, argv, opt_index, value);

      if (*value == NULL) {
        return kAssignOptErrorArgMissing;
      }

      break;
    // Fallthrough for any options that do not take an argument
    case 'p':
    case 'x':
    case 'a':
      if (*value != NULL) {
        return kAssignOptErrorArgNotAllowed;
      }

      break;
  }

  {
    uint32_t *num = NULL;

    switch (name[0]) {
      case 's':
        num = &args->stats;

        break;
      case 'w':
        num = &args->window;

        break;
    }

    if (num != NULL) {
      switch (parse_uint32_arg(*value, num)) {
        case kParseNumArgSuccess:
          return kAssignOptSuccess;
        case kAssignNumArgErrorOutOfRange:
          return kAssignOptErrorArgOutOfRange;
        case kParseNumArgErrorInvalid:
          return kAssignOptErrorArgInvalid;
      }
    }
  }

  {
    int64_t *num = NULL;

    switch (name[0]) {
      case 'f':
        num = &args->from;

        break;
      case 't':
        num = &args->to;

        break;
    }

    if (num != NULL) {
      switch (parse_int64_arg(*value, num)) {
        case kParseNumArgSuccess:
          return kAssignOptSuccess;
        case kAssignNumArgErrorOutOfRange:
          return kAssignOptErrorArgOutOfRange;
        case kParseNumArgErrorInvalid:
          return kAssignOptErrorArgInvalid;
      }
    }
  }

  switch (name[0]) {
    case 'p':
      args->print = true;

      break;
    case 'x':
      args->allow_same_file_io = true;

      break;
    case 'a':
      args->append = true;

      break;
    case 'o':
      args->output = *value;

      break;
  }

  return kAssignOptSuccess;
}

enum ParseArgsResult parse_args(struct Args *args, int argc, const char **argv,
                                const char **err_opt,
                                size_t *err_opt_prefix_end) {
  args_assign_defaults(args);

  for (int i = 1; i < argc; i++) {
    const char *arg = argv[i];
    const char *name;
    const char *value = NULL;
    size_t prefix_end;

    switch (get_opt(argv[i], &name, &value, &prefix_end)) {
      case kGetOptSuccess:;
        enum AssignOptResult res =
            assign_opt(args, argc, argv, &i, name, &value);

        if (res != kAssignOptSuccess) {
          *err_opt = arg;
          *err_opt_prefix_end = prefix_end;
        }

        switch (res) {
          case kAssignOptSuccess:
            break;
          case kAssignOptErrorArgMissing:
            return kArgsErrorArgMissing;
          case kAssignOptErrorArgOutOfRange:
            return kArgsErrorArgOutOfRange;
          case kAssignOptErrorArgInvalid:
            return kArgsErrorArgInvalid;
          case kAssignOptErrorArgNotAllowed:
            return kArgsErrorArgNotAllowed;
        }

        break;
      case kGetOptErrorNotOption:
        args->logs = strcmp(arg, "-") ? arg : NULL;

        break;
      case kGetOptErrorUnknown:
        *err_opt = arg;

        return kArgsErrorUnknownOpt;
    }
  }

  if (args->from > args->to) {
    return kArgsErrorTimeRangeInvalid;
  }

  return kArgsSuccess;
}
