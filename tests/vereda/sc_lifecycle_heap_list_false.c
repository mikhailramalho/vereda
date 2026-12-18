// RUN: --property-file %S/properties/unreach-call.prp --max-k-step 4
// RUN: -m32 --property-file %S/properties/unreach-call.prp --max-k-step 4
// EXPECT: ^VERIFICATION FAILED$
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
  struct node *head = malloc(sizeof(*head));
  struct node *n = malloc(sizeof(*n));
  if (!head || !n) return 0;
  head->next = n;
  pthread_create(&n->tid, 0, worker, 0);
  pthread_join(head->next->tid, 0);
  if (done) reach_error();
  free(n);
  free(head);
  return 0;
}
