// RUN: -m32 --property-file %S/properties/termination.prp --unwind 3
// RUN: -m64 --property-file %S/properties/termination.prp --unwind 3
// EXPECT: ^FALSE_TERMINATION$
// EXPECT-NOT: ^TRUE$
// Each level returns a-1, but the extra increment cancels the descent.
// Keep the chain short so the walker can replay the cycle (#1340).
extern unsigned __VERIFIER_nondet_uint(void);

static unsigned f0(unsigned a) { return a - 1; }
static unsigned f1(unsigned a) { return f0(a) + (f0(a + 1) - a); }
static unsigned f2(unsigned a) { return f1(a) + (f1(a + 1) - a); }
static unsigned f3(unsigned a) { return f2(a) + (f2(a + 1) - a); }
static unsigned f4(unsigned a) { return f3(a) + (f3(a + 1) - a); }
static unsigned f5(unsigned a) { return f4(a) + (f4(a + 1) - a); }
static unsigned f6(unsigned a) { return f5(a) + (f5(a + 1) - a); }

int main(void) {
  unsigned s = __VERIFIER_nondet_uint();
  if (!s)
    return 0;
  while (s > 0)
    s = f6(s + 1);
  return 0;
}
