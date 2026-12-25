// The headers promise that these return fresh or aligned memory; the program's
// own bodies all return the same block, or one off alignment.
// RUN: --incremental-bmc
// EXPECT: ^VERIFICATION SUCCESSFUL$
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
  assert(first == 2 && second == 4 && third == 6 && a[7] == 8 &&
         (unsigned long)aligned_alloc(16, 16) % 16 == 1);
  return 0;
}
