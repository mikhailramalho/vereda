// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// newlib's hypotf clears its arguments' sign bits with & 0x7fffffff, which
// InstCombine makes bitcast(fabs(y)): a NaN's masked bits must not come out
// negative (float-newlib/float_req_bl_1270a and kin, #599).
extern float __VERIFIER_nondet_float(void);
extern void reach_error(void);
typedef union { float value; int word; } U;
float hyp(float x, float y) {
  float a = x, b = y;
  int j, ha, hb;
  { U u; u.value = x; ha = u.word; } ha &= 0x7fffffff;
  { U u; u.value = y; hb = u.word; } hb &= 0x7fffffff;
  if (hb > ha) { a = y; b = x; j = ha; ha = hb; hb = j; } else { a = x; b = y; }
  if (ha < 0x7f800000) reach_error();
  return a + b;
}
int main(void) {
  float res = hyp(1.0f / 0.0f, __VERIFIER_nondet_float());
  return res != res;
}
