// RUN: -m32 --property valid-memsafety
// RUN: -m64 --property valid-memsafety
// EXPECT: ^VERIFICATION UNKNOWN: incomplete: unsupported: invalid pthread handle storage
#include <pthread.h>

static void *worker(void *arg) { return 0; }

int main(void) {
  pthread_t ids[2];
  // Enough bytes remain. The address fails the separate alignment check.
  pthread_create((pthread_t *)((char *)ids + 1), 0, worker, 0);
}
