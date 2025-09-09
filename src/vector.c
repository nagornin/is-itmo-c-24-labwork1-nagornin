#include "vector.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

// Returns a pointer to the newly allocated buffer if the capacity is not 0
void *vector_init(struct Vector *vec, size_t capacity) {
  if (capacity) {
    void *buf = malloc(capacity);

    if (buf == NULL) {
      return NULL;
    }

    vec->buf = buf;
  }

  // If the capacity is specified as 0, vec->buf is left uninitialized
  vec->capacity = capacity;
  vec->length = 0;

  return vec->buf;
}

// Returns a pointer to the (possibly) newly allocated buffer
void *vector_reserve(struct Vector *vec, size_t len) {
  if (!vec->capacity) {
    void *buf = malloc(len);

    if (buf == NULL) {
      return NULL;
    }

    vec->buf = buf;
    vec->capacity = len;
  }

  if ((vec->capacity - vec->length) < len) {
    if (len > SIZE_MAX - vec->length) {
      return NULL;
    }

    size_t new_cap =
        vec->capacity > SIZE_MAX / 2 ? SIZE_MAX : vec->capacity * 2;

    if (vec->length + len > new_cap) {
      new_cap = vec->length + len;
    }

    void *new_buf = realloc(vec->buf, new_cap);

    if (new_buf == NULL) {
      return NULL;
    }

    vec->buf = new_buf;
    vec->capacity = new_cap;
  }

  return vec->buf;
}

// Returns a pointer to the appended data
void *vector_push(struct Vector *vec, const void *data, size_t len) {
  if (vector_reserve(vec, len) == NULL) {
    return NULL;
  }

  void *new_data = memcpy((char *)vec->buf + vec->length, data, len);
  vec->length += len;

  return new_data;
}

// Returns a pointer to the inserted element
void *vector_insert(struct Vector *vec, const void *item, size_t item_size,
                    size_t index) {
  if (vector_reserve(vec, item_size) == NULL) {
    return NULL;
  }

  if (index != vec->length / item_size) {
    memmove((char *)vec->buf + item_size * (index + 1),
            (char *)vec->buf + item_size * index,
            vec->length - item_size * index);
  }

  void *new_item =
      memcpy((char *)vec->buf + item_size * index, item, item_size);

  vec->length += item_size;

  return new_item;
}

void vector_remove(struct Vector *vec, size_t item_size, size_t index,
                   size_t count) {
  if (index != vec->length / item_size) {
    memmove((char *)vec->buf + item_size * index,
            (char *)vec->buf + item_size * (index + count),
            vec->length - item_size * (index + count));
  }

  vec->length -= item_size * count;
}

void vector_destroy(struct Vector *vec) {
  if (vec->capacity) {
    free(vec->buf);
  }
}

// Returns a pointer to the (possibly) newly allocated buffer
void *vector_set_capacity(struct Vector *vec, size_t capacity) {
  void *new_buf = realloc(vec->buf, capacity);

  if (new_buf == NULL) {
    return NULL;
  }

  vec->buf = new_buf;
  vec->capacity = capacity;

  return vec->buf;
}
