// RUN: --property-file %S/properties/unreach-call.prp --max-k-step 4
// RUN: -m32 --property-file %S/properties/unreach-call.prp --max-k-step 4
// EXPECT: ^VERIFICATION UNKNOWN
#include <pthread.h>
#include <stdlib.h>
#include "../concurrency_native.h"

struct node {
  struct node *next;
  pthread_t tid;
};
struct node *selected;

int done;
void *worker(void *arg) {
  done = 1;
  return 0;
}

int main(void) {
  struct node *n = malloc(sizeof(*n));
  struct node *other = malloc(sizeof(*other));
  if (!n || !other) return 0;
  selected = n;
  pthread_create(&n->tid, 0, worker, 0);
#ifndef VEREDA_NATIVE
  other->tid = 1;
  if (__VERIFIER_nondet_int()) selected = other;
#endif
  pthread_join(selected->tid, 0);
  free(other);
  free(n);
  return 0;
}
