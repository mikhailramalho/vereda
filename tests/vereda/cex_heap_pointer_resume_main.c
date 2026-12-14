// As cex_heap_pointer_resume_nondet, with the loop in main: neither the
// assumption after the loop nor the store into a global ends the bindings of
// main's pointer locals (#1367).
// RUN: --max-k-step 5 --force-malloc-success
// RUN: -m32 --max-k-step 5 --force-malloc-success
// EXPECT: \[PROGRESS\] Resuming main
// EXPECT: (?s)  holder = p;.*  __VERIFIER_assume\(n >= 3\);\n.*  copy = holder;
// EXPECT: (?s)  hits = 1;.*  copy = holder;
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>
extern void __VERIFIER_assert(int);
extern void __VERIFIER_assume(int);
extern unsigned __VERIFIER_nondet_uint(void);
int hits;
int main(void) {
  int *p = malloc(sizeof *p);
  int *holder = p;
  unsigned n = __VERIFIER_nondet_uint();
  unsigned i = 0;
  while (i < 3 && i < n)
    i++;
  __VERIFIER_assume(n >= 3);
  hits = 1;
  int *copy = holder;
  __VERIFIER_assert(copy != p);
}
