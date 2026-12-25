// RUN: -m32 --property valid-memsafety
// RUN: -m64 --property valid-memsafety
// EXPECT: ^VERIFICATION UNKNOWN: incomplete: unsupported: invalid synchronization
#include <pthread.h>

extern void *worker(void *);

int main(void) {
  pthread_t ids[2];
  // A bounds failure must not hide the unresolved start routine.
  pthread_create(ids + 2, 0, worker, 0);
}
