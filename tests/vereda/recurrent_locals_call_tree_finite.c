// RUN: --property termination
// EXPECT: ^TRUE$
// Each helper calls the next one twice with a local's address: the audit of
// the local must not follow each of the 2^24 ways to the last one.
extern int __VERIFIER_nondet_int(void);
static void h0(int *p) { *p ^= 1; }
static void h1(int *p) { h0(p); h0(p); }
static void h2(int *p) { h1(p); h1(p); }
static void h3(int *p) { h2(p); h2(p); }
static void h4(int *p) { h3(p); h3(p); }
static void h5(int *p) { h4(p); h4(p); }
static void h6(int *p) { h5(p); h5(p); }
static void h7(int *p) { h6(p); h6(p); }
static void h8(int *p) { h7(p); h7(p); }
static void h9(int *p) { h8(p); h8(p); }
static void h10(int *p) { h9(p); h9(p); }
static void h11(int *p) { h10(p); h10(p); }
static void h12(int *p) { h11(p); h11(p); }
static void h13(int *p) { h12(p); h12(p); }
static void h14(int *p) { h13(p); h13(p); }
static void h15(int *p) { h14(p); h14(p); }
static void h16(int *p) { h15(p); h15(p); }
static void h17(int *p) { h16(p); h16(p); }
static void h18(int *p) { h17(p); h17(p); }
static void h19(int *p) { h18(p); h18(p); }
static void h20(int *p) { h19(p); h19(p); }
static void h21(int *p) { h20(p); h20(p); }
static void h22(int *p) { h21(p); h21(p); }
static void h23(int *p) { h22(p); h22(p); }
static void h24(int *p) { h23(p); h23(p); }
int main(void) {
  int v = 0;
  for (unsigned i = 0; i < 3; i++)
    if (__VERIFIER_nondet_int() > 5)
      h24(&v);
  return 0;
}
