// RUN: -m32
// RUN: -m64
// RUN: -m64 --incremental-bmc --k-induction --property unreach-call
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Calls that cannot run a function of the program: no handler, a handler of
// the library, a function the program defines itself, and an unreached call.
#define _GNU_SOURCE
#include <pthread.h>
#include <search.h>
#include <stdlib.h>
#include <string.h>
extern void reach_error(void);
static void fail(void *p) { reach_error(); }
void *lfind(const void *key, const void *base, size_t *n, size_t size,
            int (*compare)(const void *, const void *)) {
  return 0;
}
static int compare(const void *a, const void *b) {
  reach_error();
  return 0;
}
int main(void) {
  void *root = 0;
  size_t n = 0;
  int never = 0;
  pthread_atfork(0, 0, 0);
  tsearch("a", &root, (int (*)(const void *, const void *))strcmp);
  lfind("a", 0, &n, 1, compare);
  if (never)
    tdestroy(root, fail);
  return 0;
}
