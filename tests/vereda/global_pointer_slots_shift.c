// RUN: -m32 --k-induction --max-k-step 4 --ub-pointer-check=false --runtime-checks=false --sanitizer-checks=false --error-call=reach_error
// RUN: -m64 --k-induction --max-k-step 4 --ub-pointer-check=false --runtime-checks=false --sanitizer-checks=false --error-call=reach_error
// EXPECT: Loop invariant candidate @table in pointer object set @counts
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The upper bit selects one of two slots, both stable across the write.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);

unsigned counts[2];
unsigned *table[] = {&counts[0], &counts[1]};

int main(void) {
  for (;;) {
    unsigned i = __VERIFIER_nondet_uint() >> 31;
    *table[i] = (*table[i] + 1) % 10;
    if (counts[i] >= 10)
      reach_error();
  }
}
