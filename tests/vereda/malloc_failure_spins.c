// RUN: --unwind 41 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --memory-cleanup-check --prune-const-writes
// RUN: --unwind 41 --runtime-checks=false --sanitizer-checks=false --memory-event-checks --memory-leak-check --no-reachable-memory-leak --no-abnormal-memory-leak --prune-const-writes
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: forgotten memory
// EXPECT: ^\[INFO\] Walk time: .*, 0 symbols,
// A failed allocation that only spins ends its path in the endless loop,
// which no property but termination looks past: none fails, and the walk
// keeps no state for the failures (uthash's tests, where merging one per
// iteration grew with the bound).
#include <stdlib.h>

struct node { int v; struct node *next; };

int main(void) {
  struct node *head = 0;
  for (int i = 0; i < 40; ++i) {
    struct node *n = malloc(sizeof *n);
    if (n == NULL) {
      while (1) {
      }
    }
    n->v = i;
    n->next = head;
    head = n;
  }
  head = 0;
  return 0;
}
