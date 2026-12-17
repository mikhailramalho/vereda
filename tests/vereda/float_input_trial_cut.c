// RUN: --property-file %S/properties/unreach-call.prp --max-k-step 1
// EXPECT: Checking input candidate at bound 1
// EXPECT: Checking bound k = 1
// EXPECT: ^UNKNOWN$
// EXPECT-NOT: ^FALSE_REACH$
// A concrete cut still needs another configured bound.
extern float __VERIFIER_nondet_float(void);
extern void reach_error(void);

int main(void) {
  float a = __VERIFIER_nondet_float();
  float b = __VERIFIER_nondet_float();
  if (a >= 2.5f && b >= 2.5f) {
    for (int i = 0; i < 32; i++)
      a += b;
    if (a > 50.0f)
      reach_error();
  }
}
