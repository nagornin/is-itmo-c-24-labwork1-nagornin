#define _XOPEN_SOURCE
#define _POSIX_C_SOURCE 200112L
#define _GNU_SOURCE

#include "input.h"

#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>

#include "strtime.h"
#include "vector.h"

const size_t kInitialReadBufferSize = 2000000;

struct Request {
  const char *data;
  size_t length;
};

struct RequestInfo {
  const char **data_base;
  size_t data_offset;
  size_t data_length;
  uint32_t errors;
};

struct ProcessInputState {
  struct Vector *req_info_vec;
  struct Vector *req_str_vec;
  struct Vector *window_vec;
  int64_t last_timestamp;
  size_t max_window;
  int64_t max_window_from;
  int64_t max_window_to;
  size_t window_vec_offset;
};

enum ProcessChunkResult {
  kProcessChunkSuccess,
  kProcessChunkErrorOutputWriteFailed,
  kProcessChunkErrorStdoutWriteFailed,
  kProcessChunkErrorAllocFailed,
  kProcessChunkErrorInputReadFailed,
  kProcessChunkEof
};

enum ProcessLineResult {
  kProcessLineSuccess,
  kProcessLineErrorOutputWriteFailed,
  kProcessLineErrorStdoutWriteFailed,
  kProcessLineErrorAllocFailed
};

enum AddRequestResult { kAddRequestSuccess, kAddRequestErrorAllocFailed };

static int compare_requests(const struct Request *a, const struct Request *b) {
  if (a->length < b->length) {
    return -1;
  } else if (a->length > b->length) {
    return 1;
  }

  return memcmp(a->data, b->data, a->length);
}

static int bsearch_compare_requests(const void *key, const void *member) {
  const struct Request *a = key;
  const struct RequestInfo *info = member;

  const struct Request b = {.data = *info->data_base + info->data_offset,
                            .length = info->data_length};

  return compare_requests(a, &b);
}

static enum AddRequestResult add_request(struct Vector *req_info_vec,
                                         struct Vector *req_str_vec,
                                         const struct Request *req) {
  struct RequestInfo *info =
      req_info_vec->length
          ? bsearch(req, req_info_vec->buf,
                    req_info_vec->length / sizeof(struct RequestInfo),
                    sizeof(struct RequestInfo), bsearch_compare_requests)
          : NULL;

  if (info != NULL) {
    info->errors++;

    return kAddRequestSuccess;
  }

  size_t new_index = 0;

  for (; new_index < req_info_vec->length / sizeof(struct RequestInfo);
       new_index++) {
    if (bsearch_compare_requests(
            req, &((const struct RequestInfo *)req_info_vec->buf)[new_index]) <
        0) {
      break;
    }
  }

  const char *req_str = vector_push(req_str_vec, req->data, req->length);

  if (req_str == NULL) {
    return kAddRequestErrorAllocFailed;
  }

  struct RequestInfo new_info = {
      .data_base = (const char **)&req_str_vec->buf,
      .data_offset = (size_t)(req_str - (const char *)req_str_vec->buf),
      .data_length = req->length,
      .errors = 1};

  return vector_insert(req_info_vec, &new_info, sizeof(struct RequestInfo),
                       new_index) == NULL
             ? kAddRequestErrorAllocFailed
             : kAddRequestSuccess;
}

static enum ProcessLineResult process_line(
    const struct ProcessInputParams *params, struct ProcessInputState *state,
    FILE *output, const char *line, size_t line_len) {
  char *time_end = NULL;

  if (params->from > INT64_MIN || params->to < INT64_MAX || params->window) {
    char *time_start = memchr(line, '[', line_len - 1);

    if (time_start == NULL) {
      return kProcessLineSuccess;
    }

    time_end =
        memchr(time_start + 1, ']', line_len - (size_t)(time_start - line) - 1);

    if (time_end == NULL) {
      return kProcessLineSuccess;
    }

    time_t timestamp = strtime((const uint8_t *)time_start + 1,
                               (size_t)(time_end - time_start));

    state->last_timestamp = timestamp;

    if (timestamp < params->from || timestamp > params->to) {
      return kProcessLineSuccess;
    }
  }

  if (output != NULL) {
    char *req_start =
        memchr(time_end == NULL ? line : time_end + 1, '"',
               time_end == NULL ? line_len - 1
                                : line_len - (size_t)(time_end - line) - 1);

    if (req_start == NULL) {
      return kProcessLineSuccess;
    }

    char *req_end =
        memrchr(req_start + 1, '"', line_len - (size_t)(req_start - line) - 1);

    if (req_end == NULL) {
      return kProcessLineSuccess;
    }

    if (line_len - (size_t)(req_end - line) < 2 || req_end[2] != '5') {
      return kProcessLineSuccess;
    }

    if (fwrite(line, 1, line_len, output) != line_len) {
      return kProcessLineErrorOutputWriteFailed;
    }

    if (params->print && fwrite(line, 1, line_len, stdout) != line_len) {
      return kProcessLineErrorStdoutWriteFailed;
    }

    if (params->stats) {
      const struct Request req = {.data = req_start + 1,
                                  .length = (size_t)(req_end - req_start - 1)};

      switch (add_request(state->req_info_vec, state->req_str_vec, &req)) {
        case kAddRequestSuccess:
          break;
        case kAddRequestErrorAllocFailed:
          return kProcessLineErrorAllocFailed;
      }
    }
  }

  return kProcessLineSuccess;
}

static size_t find_line(const char *buf, size_t *buf_offset, size_t chunk_len,
                        const char **line) {
  char *end = memchr(buf + *buf_offset, '\n', chunk_len);

  if (end == NULL) {
    return 0;
  }

  *line = buf + *buf_offset;
  size_t line_len = (size_t)(end - *line) + 1;
  *buf_offset += line_len;

  return line_len;
}

static int qsort_compare_requests(const void *a, const void *b) {
  uint32_t x = ((const struct RequestInfo *)a)->errors;
  uint32_t y = ((const struct RequestInfo *)b)->errors;

  return (x < y) - (x > y);
}

enum ProcessChunkResult process_chunk(const struct ProcessInputParams *params,
                                      struct ProcessInputState *state,
                                      struct Vector *file_vec,
                                      size_t *read_offset, int input_fd,
                                      FILE *output) {
  ssize_t read_res = read(input_fd, (char *)file_vec->buf + *read_offset,
                          file_vec->capacity - *read_offset);

  if (!read_res) {
    return kProcessChunkEof;
  } else if (read_res == -1) {
    return kProcessChunkErrorInputReadFailed;
  }

  size_t bytes_read = (size_t)read_res;
  *read_offset += bytes_read;
  size_t buf_offset = 0;

  while (true) {
    const char *line = NULL;

    size_t line_len =
        find_line(file_vec->buf, &buf_offset, *read_offset - buf_offset, &line);

    if (line == NULL) {
      break;
    }

    time_t prev_timestamp = state->last_timestamp;

    enum ProcessLineResult res =
        process_line(params, state, output, line, line_len);

    // Skip the line and restore the current timestamp if it's earlier than
    // prev_timestamp
    if ((params->to < INT64_MAX || params->from > INT64_MIN ||
         params->window) &&
        state->last_timestamp < prev_timestamp) {
      state->last_timestamp = prev_timestamp;

      continue;
    }

    if (params->to < INT64_MAX && state->last_timestamp > params->to) {
      return kProcessChunkEof;
    }

    if (params->from > INT64_MIN && state->last_timestamp < params->from) {
      continue;
    }

    if (params->window) {
      struct Vector *vec = state->window_vec;

      if (vector_push(vec, &state->last_timestamp, sizeof(int64_t)) == NULL) {
        return kProcessChunkErrorAllocFailed;
      }

      int64_t *buf = vec->buf;
      size_t vec_len = vec->length / sizeof(int64_t);

      while (imaxabs(buf[vec_len - 1] - buf[state->window_vec_offset]) >
             params->window) {
        state->window_vec_offset++;
      }

      size_t offset = state->window_vec_offset;

      if (vec->capacity / sizeof(int64_t) == vec_len) {
        vector_remove(vec, sizeof(int64_t), 0, offset);
        state->window_vec_offset = offset = 0;
        vec_len = vec->length / sizeof(int64_t);
      }

      size_t window_len = vec_len - offset;

      if (window_len > state->max_window) {
        state->max_window = window_len;
        state->max_window_from = buf[offset];
        state->max_window_to = buf[offset + window_len - 1];
      }
    }

    switch (res) {
      case kProcessLineSuccess:
        break;
      default:
        return (enum ProcessChunkResult)res;
    }
  }

  memmove(file_vec->buf, (char *)file_vec->buf + buf_offset,
          *read_offset - buf_offset);

  *read_offset -= buf_offset;

  if (*read_offset == file_vec->capacity &&
      vector_set_capacity(file_vec, file_vec->capacity * 2) == NULL) {
    return kProcessChunkErrorAllocFailed;
  }

  return kProcessChunkSuccess;
}

enum ProcessInputResult process_input(const struct ProcessInputParams *params,
                                      int input_fd, FILE *output) {
  struct Vector file_vec;

  if (vector_init(&file_vec, kInitialReadBufferSize) == NULL) {
    return kProcessInputErrorAllocFailed;
  }

  struct Vector req_info_vec, req_str_vec, window_vec;
  vector_init(&req_info_vec, 0);
  vector_init(&req_str_vec, 0);
  vector_init(&window_vec, 0);

  struct ProcessInputState state = {.req_info_vec = &req_info_vec,
                                    .req_str_vec = &req_str_vec,
                                    .window_vec = &window_vec,
                                    .last_timestamp = INT64_MIN,
                                    .max_window = 0,
                                    .window_vec_offset = 0};

  size_t read_offset = 0;
  enum ProcessInputResult res;

  while (true) {
    enum ProcessChunkResult chunk_res = process_chunk(
        params, &state, &file_vec, &read_offset, input_fd, output);

    switch (chunk_res) {
      case kProcessChunkSuccess:
      case kProcessChunkEof:
        res = kProcessInputSuccess;

        break;
      default:
        res = (enum ProcessInputResult)chunk_res;

        goto cleanup;
    }

    if (chunk_res == kProcessChunkEof) {
      break;
    }
  }

  if (params->stats) {
    size_t total_count = req_info_vec.length / sizeof(struct RequestInfo);

    qsort(req_info_vec.buf, total_count, sizeof(struct RequestInfo),
          qsort_compare_requests);

    size_t display_count =
        params->stats > total_count ? total_count : params->stats;

    for (size_t i = 0; i < display_count; i++) {
      const struct RequestInfo *info =
          &((const struct RequestInfo *)req_info_vec.buf)[i];

      printf("(%u) %.*s\n", info->errors, (int)info->data_length,
             (const char *)req_str_vec.buf + info->data_offset);
    }
  }

  if (state.max_window) {
    char from_buf[20];
    struct tm *from_tm = gmtime(&state.max_window_from);
    strftime(from_buf, 20, "%F %H:%M:%S", from_tm);
    char to_buf[20];
    struct tm *to_tm = gmtime(&state.max_window_to);
    strftime(to_buf, 20, "%F %H:%M:%S", to_tm);

    printf("Max window: %zu requests from %.*s to %.*s\n", state.max_window, 19,
           from_buf, 19, to_buf);
  }

cleanup:
  vector_destroy(&req_info_vec);
  vector_destroy(&req_str_vec);
  vector_destroy(&window_vec);
  vector_destroy(&file_vec);

  return res;
}
