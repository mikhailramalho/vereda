// RUN: --property-file %S/properties/unreach-call.prp --unwind 4
// RUN: -m32 --property-file %S/properties/unreach-call.prp --unwind 4
// EXPECT: ^VERIFICATION UNKNOWN
#include <pthread.h>
#include <stdlib.h>
#include "../concurrency_native.h"

struct node {
  pthread_t tid;
  struct node *next;
};

void *worker(void *arg) { return 0; }

int main(void) {
  struct node *head = malloc(sizeof(*head));
  struct node *tail = malloc(sizeof(*tail));
  if (!head || !tail) return 0;
  head->next = tail;
  tail->next = 0;
  pthread_create(&head->tid, 0, worker, 0);
  pthread_t other;
  pthread_create(&other, 0, worker, 0);
#ifdef VEREDA_NATIVE
  tail->tid = other;
#else
  tail->tid = 2;
#endif
  // The first iteration loads a direct handle and the second follows next.
  for (struct node *p = head; p; p = p->next)
    pthread_join(p->tid, 0);
  free(tail);
  free(head);
  return 0;
}
