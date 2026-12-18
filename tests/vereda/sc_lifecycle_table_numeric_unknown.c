// RUN: --property-file %S/properties/unreach-call.prp --max-k-step 2
// EXPECT: ^VERIFICATION UNKNOWN
#include <pthread.h>
#include "../concurrency_native.h"

pthread_t table[2], *selected;
void *worker(void *arg) { return 0; }
int main(void) {
  pthread_create(&table[0], 0, worker, 0);
  selected = &table[0];
#ifndef VEREDA_NATIVE
  table[1] = 1;
  if (__VERIFIER_nondet_int()) selected = &table[1];
#endif
  pthread_join(*selected, 0);
  return 0;
}
