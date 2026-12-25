// The headers declare strlen pure and pthread_self const; the program's own
// bodies count their calls, and run although the results are unused. (Compilers drop them: a
// header's pure and const hold even with -fno-builtin.)
// RUN: --incremental-bmc
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
#include <pthread.h>
#include <string.h>
static int count;
size_t strlen(const char *s) { return ++count; }
pthread_t pthread_self(void) { return ++count; }
int main(void) {
  strlen("a");
  pthread_self();
  assert(count == 2);
  return 0;
}
