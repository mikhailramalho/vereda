// RUN: -m32 --property unreach-call --k-induction --max-k-step 1
// RUN: -m64 --property unreach-call --k-induction --max-k-step 1
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A rotation never places two adjacent ones in this register.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int main(void) {
  unsigned x = 1;
  for (;;) {
    if (x == 3)
      reach_error();
    if (__VERIFIER_nondet_uint())
      x = ((x << 1) | (x >> 3)) & 15;
  }
}
