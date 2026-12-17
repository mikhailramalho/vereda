// RUN: --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 1
// EXPECT: ^VERIFICATION UNKNOWN
// A failure on the final inner visit must block a proof before the base catches up.
extern int __VERIFIER_nondet_int(void);
extern void abort(void);
void reach_error(void) { abort(); }

int main(void) {
  unsigned a = 0, b = 0;
  unsigned *grid[2][3];
  for (int i = 0; i < 2; ++i)
    for (int j = 0; j < 3; ++j) {
      grid[i][j] = __VERIFIER_nondet_int() ? &a : &b;
      if (i == 1 && j == 2 && grid[i][j] != grid[0][0])
        reach_error();
    }
  while (__VERIFIER_nondet_int())
    ++a;
}
