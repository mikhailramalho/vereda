// RUN: -m32 --property-file %S/properties/termination.prp --unwind 3
// RUN: -m64 --property-file %S/properties/termination.prp --unwind 3
// EXPECT: ^A linear ranking bounds every continuing iteration of each remaining loop$
// EXPECT: ^TRUE$
// Each level returns a-1 modulo the unsigned width. The proof needs
// the result in the loop guard through the ordinary ranking transition,
// with overlapping calls at a+k (#1340).
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);

static unsigned f0(unsigned a) { return a - 1; }
static unsigned f1(unsigned a) { return f0(a) + (f0(a + 1) - a); }
static unsigned f2(unsigned a) { return f1(a) + (f1(a + 1) - a); }
static unsigned f3(unsigned a) { return f2(a) + (f2(a + 1) - a); }
static unsigned f4(unsigned a) { return f3(a) + (f3(a + 1) - a); }
static unsigned f5(unsigned a) { return f4(a) + (f4(a + 1) - a); }
static unsigned f6(unsigned a) { return f5(a) + (f5(a + 1) - a); }
static unsigned f7(unsigned a) { return f6(a) + (f6(a + 1) - a); }
static unsigned f8(unsigned a) { return f7(a) + (f7(a + 1) - a); }
static unsigned f9(unsigned a) { return f8(a) + (f8(a + 1) - a); }
static unsigned f10(unsigned a) { return f9(a) + (f9(a + 1) - a); }
static unsigned f11(unsigned a) { return f10(a) + (f10(a + 1) - a); }
static unsigned f12(unsigned a) { return f11(a) + (f11(a + 1) - a); }
static unsigned f13(unsigned a) { return f12(a) + (f12(a + 1) - a); }
static unsigned f14(unsigned a) { return f13(a) + (f13(a + 1) - a); }
static unsigned f15(unsigned a) { return f14(a) + (f14(a + 1) - a); }
static unsigned f16(unsigned a) { return f15(a) + (f15(a + 1) - a); }
static unsigned f17(unsigned a) { return f16(a) + (f16(a + 1) - a); }
static unsigned f18(unsigned a) { return f17(a) + (f17(a + 1) - a); }
static unsigned f19(unsigned a) { return f18(a) + (f18(a + 1) - a); }
static unsigned f20(unsigned a) { return f19(a) + (f19(a + 1) - a); }

int main(void) {
  unsigned s = __VERIFIER_nondet_uint();
  __VERIFIER_assume(s > 0);
  while (s > 0)
    s = f20(s);
  return 0;
}
