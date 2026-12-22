// RUN: -m32 --k-induction --max-k-step 32 --termination --prune-const-writes
// RUN: -m64 --k-induction --max-k-step 32 --termination --prune-const-writes
// RUN: -m32 -DHEAP --k-induction --max-k-step 32 --termination --prune-const-writes
// RUN: -m64 -DHEAP --k-induction --max-k-step 32 --termination --prune-const-writes
// EXPECT: ^FAILED CHECK: non-termination$
// EXPECT: repeated loop-header state
// Every cycle needs the call. The fixed allocation also exceeds the
// promotion budget but its accessed cell has a precise footprint.
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
int ready, g;
void init(void) {
  ready = 1;
  g = 3;
}

int main(void) {
#ifdef HEAP
  int *p = malloc(16 * sizeof *p);
  if (!p)
    abort();
  p[0] = 1;
#endif
  while (1) {
    int x = __VERIFIER_nondet_int();
#ifdef HEAP
    if (x == 7)
      __builtin_unreachable();
#endif
    if (x)
      init();
    else if (ready) {
      if (g <= 0)
        return 0;
    } else
      return 0;
#ifdef HEAP
    if (!p[0])
      return 0;
#endif
  }
}
