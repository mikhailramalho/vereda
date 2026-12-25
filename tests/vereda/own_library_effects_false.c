// The false twin of own_library_effects.c: the calls are not dropped.
// RUN: --incremental-bmc
// EXPECT: ^VERIFICATION FAILED$
#include <assert.h>
#include <pthread.h>
#include <string.h>
static int count;
size_t strlen(const char *s) { return ++count; }
pthread_t pthread_self(void) { return ++count; }
int main(void) {
  strlen("a");
  pthread_self();
  assert(count == 0);
  return 0;
}
