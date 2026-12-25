// kinduction_settled_step_resume_safe with a nondet step in the first loop:
// x == z must still be proved, by the same bound.
// RUN: -m32 --k-induction --max-k-step 4 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --k-induction --max-k-step 4 --property-file %S/properties/unreach-call.prp
// EXPECT: Dropped loop invariant candidate %y.0 in \[0,4\)
// EXPECT: Proved by k-induction at bound 3
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
void __VERIFIER_assert(int cond) { (void)cond; }
static unsigned st[2] = {0, 0};
static void second(void) {
  int y = 0;
  while (__VERIFIER_nondet_uint()) {
    __VERIFIER_assert(y < 3);
    y++;
    if (st[1] == 3)
      reach_error();
    st[1] = st[0];
    st[0] = (st[0] == 2) ? 3 : ((st[0] ^ 1u) & 1u);
  }
}
int main(void) {
  unsigned x = 0, z = 0;
  while (__VERIFIER_nondet_uint()) {
    unsigned d = __VERIFIER_nondet_uint() & 7u;
    x += d;
    z += d;
    if (x != z)
      reach_error();
  }
  second();
}
