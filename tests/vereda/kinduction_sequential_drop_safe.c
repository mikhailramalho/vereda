// RUN: -m32 --k-induction --max-k-step 12
// RUN: -m64 --k-induction --max-k-step 12
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The twin of kinduction_sequential_drop_false: the first loop keeps x in
// [0,3], so the candidate survives both steps and proves the second loop.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int main(void) {
  int x = 0;
  while (__VERIFIER_nondet_uint())
    if (x < 3)
      x++;
  while (__VERIFIER_nondet_uint())
    if (x == 6)
      reach_error();
}
