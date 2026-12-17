// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
#include <pthread.h>
#include <stdatomic.h>
#include "../concurrency_native.h"

union {
  _Atomic unsigned word;
  _Atomic unsigned short half[2];
} data;
unsigned short prior;

void *worker(void *arg) {
  prior = atomic_exchange(&data.half[0], 0x1234);
  return 0;
}

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  unsigned old = atomic_fetch_xor(&data.word, ~0u);
  pthread_join(t, 0);

  union { unsigned word; unsigned short half[2]; } mask;
  mask.word = 0;
  mask.half[0] = 0x1234;
  unsigned final = data.word;
  int worker_first = prior == 0 && old == mask.word && final == ~mask.word;
  if (worker_first) reach_error();
  return 0;
}
