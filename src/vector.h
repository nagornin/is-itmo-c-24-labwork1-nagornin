#include <stddef.h>

struct Vector {
  void *buf;
  size_t capacity;
  size_t length;
};

void *vector_init(struct Vector *vec, size_t capacity);
void *vector_push(struct Vector *vec, const void *data, size_t len);

void *vector_insert(struct Vector *vec, const void *data, size_t item_size,
                    size_t index);

void *vector_reserve(struct Vector *vec, size_t len);

void vector_remove(struct Vector *vec, size_t item_size, size_t index,
                   size_t count);

void vector_destroy(struct Vector *vec);
void *vector_set_capacity(struct Vector *vec, size_t capacity);
