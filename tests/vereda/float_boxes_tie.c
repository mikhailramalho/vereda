// RUN: --property unreach-call --incremental-bmc
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Branching float boxes: open
// s and p can be exactly 0, so the claims s >= 0 and p >= 0 leave no room to
// spare. Branching stops at such a point: going on takes millions of boxes.
extern void reach_error(void);
extern void abort(void);
extern float __VERIFIER_nondet_float(void);
int main(void) {
  float s = 0, p = 0;
  for (int i = 0; i < 4; i++) {
    float x = __VERIFIER_nondet_float();
    if (!(x >= -1.0f && x <= 1.0f))
      return 0;
    float r = x > 0.25f ? x - 0.25f : 0.0f;
    float q = x < 0.25f ? 0.25f - x : 0.0f;
    s += r * 0.5f;
    p += q * 0.5f;
    if (r > 0 && q > 0) {
      reach_error();
      abort();
    }
  }
  if (s < 0 || p < 0 || (s >= 1.5f && p > 0.5f)) {
    reach_error();
    abort();
  }
  return 0;
}
