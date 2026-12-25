// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 12
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 12
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: finished by base case
// EXPECT: Proved by k-induction
// A nest of constant loops, in a function called twice before the main
// loop, checks every cell the main loop reads. The false twin skips the
// last column.
extern int __VERIFIER_nondet_int(void);
extern void abort(void);
void reach_error(void) { abort(); }
int h[2][3][3];
static int cell(int id, int i, int j) { return h[id][i][j]; }
static int ready(int id) {
  for (int i = 0; i < 3; i++)
    for (int j = 0; j < 3; j++)
      if (cell(id, i, j) != 0)
        return 0;
  return 1;
}
int main(void) {
  h[0][0][0] = __VERIFIER_nondet_int();
  h[0][0][1] = __VERIFIER_nondet_int();
  h[0][0][2] = __VERIFIER_nondet_int();
  h[0][1][0] = __VERIFIER_nondet_int();
  h[0][1][1] = __VERIFIER_nondet_int();
  h[0][1][2] = __VERIFIER_nondet_int();
  h[0][2][0] = __VERIFIER_nondet_int();
  h[0][2][1] = __VERIFIER_nondet_int();
  h[0][2][2] = __VERIFIER_nondet_int();
  h[1][0][0] = __VERIFIER_nondet_int();
  h[1][0][1] = __VERIFIER_nondet_int();
  h[1][0][2] = __VERIFIER_nondet_int();
  h[1][1][0] = __VERIFIER_nondet_int();
  h[1][1][1] = __VERIFIER_nondet_int();
  h[1][1][2] = __VERIFIER_nondet_int();
  h[1][2][0] = __VERIFIER_nondet_int();
  h[1][2][1] = __VERIFIER_nondet_int();
  h[1][2][2] = __VERIFIER_nondet_int();
  if (!ready(0) || !ready(1))
    return 0;
  int x = 0;
  while (1) {
    if (h[0][2][2] + h[1][1][2] + x != 0)
      reach_error();
    x = __VERIFIER_nondet_int() ? 0 : -x;
  }
}
