// RUN: -m32 --k-induction --property-file %S/properties/unreach-call.prp
// RUN: -m64 --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT: Checking base bound k = 3 before exact inductive solving
// EXPECT: ^FALSE_REACH$
// EXPECT-NOT: ^TRUE$
// A SAT arbitrary-state division abstraction requests an exact refinement.
// The reachable prefix must get its next bound before that query proceeds.
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
int main(void) {
  unsigned n = (unsigned)__VERIFIER_nondet_int() & 255u;
  unsigned d = ((n >> 3) & 7u) + 1u;
  unsigned q = n / d;
  unsigned i = 0;
  while (__VERIFIER_nondet_int()) {
    if (i == 2 && q == 1) reach_error();
    ++i;
  }
}
