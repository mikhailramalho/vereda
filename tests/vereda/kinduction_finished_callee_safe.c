// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 12
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 12
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: finished by base case
// EXPECT: Proved by k-induction
// A loop of three iterations with an early exit, in a function called
// twice before the main loop, fixes the values the main loop relies on.
// The false twin never checks the second value.
extern int __VERIFIER_nondet_int(void);
extern void abort(void);
void reach_error(void) { abort(); }
int h0, h1;
static int read(int id) { return id == 0 ? h0 : h1; }
static int ready(int id) {
  for (int v = 0; v < 3; v++)
    if (read(id) != 0)
      return 0;
  return 1;
}
int main(void) {
  h0 = __VERIFIER_nondet_int();
  h1 = __VERIFIER_nondet_int();
  if (!ready(0) || !ready(1))
    return 0;
  int x = 0;
  while (1) {
    if (h0 + h1 + x != 0)
      reach_error();
    x = __VERIFIER_nondet_int() ? 0 : -x;
  }
}
