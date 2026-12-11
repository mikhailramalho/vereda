// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 5 -v
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 5 -v -D EMPTY_ASM
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// EXPECT-NOT: Proved by k-induction
#include <stdlib.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
void reach_error(void) { abort(); }
struct entry { char *p; int n; };
struct entry h[4];
int main(void) {
  char target = 7;
  h[0].p = &target;
  unsigned round = 0;
  while (__VERIFIER_nondet_int()) {
    unsigned i = __VERIFIER_nondet_uint();
    unsigned j = __VERIFIER_nondet_uint();
    __VERIFIER_assume(i < 4 && j < 4);
#ifdef EMPTY_ASM
    __asm__ volatile("" : : "r"(h) : "memory");
#else
    // Unlike the empty spelling, this survives IR preparation and exercises
    // the header's provenance lambda before the scalar store/read.
    __asm__ volatile("movl $0, %%eax" : : "r"(h) : "eax", "memory");
#endif
    if (__VERIFIER_nondet_int())
      h[i].n = (int)i;
    else
      h[i].n = (int)j;
    char *q = h[j].p;
    if (round > 1 && q && *q == 7) reach_error();
    ++round;
  }
  return 0;
}
