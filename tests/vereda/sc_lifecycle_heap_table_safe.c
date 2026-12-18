// RUN: --property-file %S/properties/unreach-call.prp --max-k-step 4
// RUN: -m32 --property-file %S/properties/unreach-call.prp --max-k-step 4
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
#include <stdlib.h>
#include "../concurrency_native.h"

struct node {
  struct node *next;
  pthread_t tid;
};

int done;
void *worker(void *arg) {
  done = 1;
  return 0;
}

int main(void) {
  struct node **table = malloc(2 * sizeof(*table));
  struct node *n = malloc(sizeof(*n));
  if (!table || !n) return 0;
  table[1] = n;
  pthread_create(&n->tid, 0, worker, 0);
  pthread_join(table[1]->tid, 0);
  if (!done) reach_error();
  free(table[1]);
  free(table);
  return 0;
}
