// RUN: -m32 --property-file %S/properties/termination.prp --unwind 3
// RUN: -m64 --property-file %S/properties/termination.prp --unwind 3
// MODE: FUTURE
// Vereda: verdict FAILED
// Currently UNKNOWN: the bounded walk reports a failed unwinding assertion.
// EXPECT: ^A linear ranking bounds every continuing iteration of each remaining loop$
// EXPECT: ^TRUE$
// The ordinary call transition must preserve next's stride and the even
// bound established before the loop. The unused fan-out chain also checks
// that proving termination does not require expanding its result (#1314).
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
static unsigned f0(unsigned a) { return a * 3 + 1; }
static unsigned f1(unsigned a) { return f0(a) ^ f0(a + 1); }
static unsigned f2(unsigned a) { return f1(a) ^ f1(a + 1); }
static unsigned f3(unsigned a) { return f2(a) ^ f2(a + 1); }
static unsigned f4(unsigned a) { return f3(a) ^ f3(a + 1); }
static unsigned f5(unsigned a) { return f4(a) ^ f4(a + 1); }
static unsigned f6(unsigned a) { return f5(a) ^ f5(a + 1); }
static unsigned f7(unsigned a) { return f6(a) ^ f6(a + 1); }
static unsigned f8(unsigned a) { return f7(a) ^ f7(a + 1); }
static unsigned f9(unsigned a) { return f8(a) ^ f8(a + 1); }
static unsigned f10(unsigned a) { return f9(a) ^ f9(a + 1); }
static unsigned f11(unsigned a) { return f10(a) ^ f10(a + 1); }
static unsigned f12(unsigned a) { return f11(a) ^ f11(a + 1); }
static unsigned f13(unsigned a) { return f12(a) ^ f12(a + 1); }
static unsigned f14(unsigned a) { return f13(a) ^ f13(a + 1); }
static unsigned f15(unsigned a) { return f14(a) ^ f14(a + 1); }
static unsigned f16(unsigned a) { return f15(a) ^ f15(a + 1); }
static unsigned f17(unsigned a) { return f16(a) ^ f16(a + 1); }
static unsigned f18(unsigned a) { return f17(a) ^ f17(a + 1); }
static unsigned f19(unsigned a) { return f18(a) ^ f18(a + 1); }
static unsigned f20(unsigned a) { return f19(a) ^ f19(a + 1); }
static unsigned next(unsigned i) { return i + 2; }

int main(void) {
  unsigned n = __VERIFIER_nondet_uint(), s = __VERIFIER_nondet_uint();
  __VERIFIER_assume(n % 2 == 0);
  for (unsigned i = 0; i != n; i = next(i))
    s = f20(s);
  return s;
}
