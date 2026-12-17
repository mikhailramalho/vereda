// RUN: --property-file %S/properties/no-data-race.prp
// EXPECT: ^TRUE$
// These two writes to the same byte cannot occur on the same path.
#include <pthread.h>

extern int __VERIFIER_nondet_int(void);
int choice, shared;
static void *worker(void *arg) {
  if (choice)
    shared = 1;
  return 0;
}

int main(void) {
  pthread_t t;
  choice = __VERIFIER_nondet_int();
  pthread_create(&t, 0, worker, 0);
  if (!choice)
    shared = 2;
  return 0;
}
