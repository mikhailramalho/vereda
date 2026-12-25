// A false twin of own_library_returns.c: a header's promise that the body
// does not keep.
// RUN: --incremental-bmc
// EXPECT: ^VERIFICATION FAILED$
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static _Alignas(16) char pool[32];
void *malloc(size_t n) { return pool; }
void *calloc(size_t n, size_t size) { return pool; }
void *aligned_alloc(size_t align, size_t n) { return pool + 1; }
char *strdup(const char *s) { return pool; }
char *tempnam(const char *dir, const char *prefix) { return pool; }
int main(void) {
  char *a = malloc(1), *b = malloc(1), *c = calloc(1, 1), *d = strdup("");
  char *e = tempnam("", ""), *f = tempnam("", "");
  *a = 1;
  *b = 2;
  int first = *a;
  *c = 3;
  *d = 4;
  int second = *c;
  *e = 5;
  *f = 6;
  int third = *e;
  a[7] = 7;
  pool[7] = 8;
  assert((unsigned long)aligned_alloc(16, 16) % 16 == 0);
  return 0;
}
