// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^TRUE$
// A pointer compare-and-swap yields { ptr, i1 }. At a thread switch after it
// the memory-leak roots unpack that aggregate, whose flag is one bit wide.
#include <pthread.h>
#include <stdlib.h>
static void *head;
static void *worker(void *arg) {
  void *expected = 0;
  void *node = malloc(4);
  if (!__atomic_compare_exchange_n(&head, &expected, node, 0, __ATOMIC_SEQ_CST,
                                   __ATOMIC_SEQ_CST))
    free(node);
  return arg;
}
int main(void) {
  pthread_t a, b;
  pthread_create(&a, 0, worker, 0);
  pthread_create(&b, 0, worker, 0);
  pthread_join(a, 0);
  pthread_join(b, 0);
  free(head);
  return 0;
}
