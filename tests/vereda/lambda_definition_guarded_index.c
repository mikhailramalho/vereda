// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The copy loop becomes a summary lambda over dst's object. The final read
// indexes it through malloc's null choice; the lambda's definition at that
// index was folded under its own guard into the definition itself, which
// left the summary's element free (aws_byte_buf_write_from_whole_buffer).
#include <stdint.h>
#include <stdlib.h>
unsigned long __VERIFIER_nondet_ulong(void);
void reach_error(void) { abort(); }
struct buf {
  unsigned long len;
  unsigned char *buffer;
  unsigned long capacity;
};
int is_valid(struct buf *b) { return b->capacity && b->len <= b->capacity && b; }
void allocate(struct buf *b) {
  b->buffer = malloc(b->capacity);
  if (!b->buffer)
    abort();
}
void copy(void *dst, void *src, unsigned long n) {
  if (!(dst != src || (uintptr_t)dst >= n))
    abort();
  for (unsigned long i = 0; i < n; ++i)
    ((char *)dst)[i] = ((char *)src)[i];
}
int write(struct buf *b, unsigned char *src, unsigned long len) {
  if (b->len > 1 || len + len > b->capacity)
    return 0;
  copy(b->buffer + b->len, src, len);
  return 1;
}
void match(unsigned char *a, unsigned char *b, unsigned long len) {
  unsigned long i = __VERIFIER_nondet_ulong();
  if (i < len && a[i] != b[i])
    reach_error();
}
int main(void) {
  struct buf b = {__VERIFIER_nondet_ulong(), 0, __VERIFIER_nondet_ulong()};
  struct buf src = {__VERIFIER_nondet_ulong(), 0, __VERIFIER_nondet_ulong()};
  if (b.capacity > 10)
    return 0;
  allocate(&b);
  is_valid(&b);
  allocate(&src);
  if (!is_valid(&src))
    return 0;
  unsigned long len = b.len;
  if (write(&b, src.buffer, src.len))
    match(b.buffer + len, src.buffer, src.len);
  return 0;
}
