// RUN: -m32 --property termination --incremental-bmc --k-induction --max-k-step 6
// RUN: -m64 --property termination --incremental-bmc --k-induction --max-k-step 6
// EXPECT: ^FALSE_TERMINATION$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The jumps into the loop make it irreducible. FixIrreducible moves the phis
// of put and get to a new header and gives them poison on the edges that do
// not lead to their uses; the walk reads any value there. From pc 0 the loop
// repeats a = 2 with d = 4 under the inputs 0, 1.
extern int __VERIFIER_nondet_int(void);
int pc;
unsigned step(void) {
  unsigned a, d;
  if (pc == 1)
    goto put;
  if (pc == 2)
    goto get;
  a = 0;
  while (1) {
    a = (a + 1u) & 3u;
    d = a;
  put:
    d = __VERIFIER_nondet_int() ? d ^ 1u : 4u;
    if (d == 7u)
      break;
  get:
    a = __VERIFIER_nondet_int() ? 2u : d & 2u;
  }
  return a;
}
int main(void) {
  pc = __VERIFIER_nondet_int();
  if (pc < 0 || pc > 2)
    return 0;
  return (int)step();
}
