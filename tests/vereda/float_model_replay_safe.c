// RUN: -m32 --k-induction --property-file %S/properties/unreach-call.prp
// RUN: -m64 --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT-NOT: Checking concrete failure from floating-point model replay
// EXPECT: Retrying exact base FP checks
// EXPECT: ^VERIFICATION SUCCESSFUL$
// An abstract product can reach x + x even though y < 2 keeps the exact one
// below it. Ranges do not relate the two sides, so they cannot settle this.
// Adding and taking away 4096 leaves only inputs with few fraction bits, which
// keeps the exact query cheap.
extern float __VERIFIER_nondet_float(void);
extern void reach_error(void);

int main(void) {
  float x = __VERIFIER_nondet_float(), y = __VERIFIER_nondet_float();
  if (x > 1 && x < 2 && y > 1 && y < 2 && x != y &&
      x + 4096 - 4096 == x && y + 4096 - 4096 == y && x * y >= x + x)
    reach_error();
}
