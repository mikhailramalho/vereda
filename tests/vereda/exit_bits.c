// Every possible exit carries the same low bit and noncontiguous mask.
// RUN: --incremental-bmc --k-step 2 --max-k-step 129 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);

int main(void) {
  unsigned x = 5;
  for (unsigned i = 0; i < 127 && __VERIFIER_nondet_uint(); ++i)
    x += 8;
  if (x % 2 != 1 || (x & 5) != 5)
    reach_error();
  return 0;
}
