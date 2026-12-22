// RUN: --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --ub-data-race-check --prune-const-writes
// EXPECT-NOT: Static race
// EXPECT: ^FAILED CHECK: data-race$
// A call after creation reads the last byte of a worker's wider write.
#include <pthread.h>

unsigned word;
static void *worker(void *arg) {
  word = 1;
  return 0;
}

static int read_byte(void) { return ((unsigned char *)&word)[sizeof(word) - 1]; }

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  return read_byte();
}
