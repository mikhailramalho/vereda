// EXPECT: ^VERIFICATION FAILED$
// The converted integer also selects an array cell.
extern float __VERIFIER_nondet_float(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int main(void) {
  float x = __VERIFIER_nondet_float();
  __VERIFIER_assume(x >= 0.0f && x <= 9.5f);
  int a[10] = {0};
  int i = (int)(x * 1.0f);
  a[i] = i;
  float f = x - (float)i;
  __VERIFIER_assert(f >= 0.0f && f < 0.9999990f && a[i] <= 8);
  return 0;
}
