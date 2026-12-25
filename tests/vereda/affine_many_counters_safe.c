// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 2
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 2
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Fifty counters move by one, two or three times a shared step.
// The first step gets only the differences between counters that move alike.
// EXPECT-NOT: Loop invariant candidate .*[2-9]\*
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_error(void) __attribute__((noreturn));
void reach_error(void) { __VERIFIER_error(); }
int main(void) {
  unsigned x0 = 0; unsigned x1 = 1; unsigned x2 = 2; unsigned x3 = 3;
  unsigned x4 = 4; unsigned x5 = 5; unsigned x6 = 6; unsigned x7 = 7;
  unsigned x8 = 8; unsigned x9 = 9; unsigned x10 = 10; unsigned x11 = 11;
  unsigned x12 = 12; unsigned x13 = 13; unsigned x14 = 14;
  unsigned x15 = 15; unsigned x16 = 16; unsigned x17 = 17;
  unsigned x18 = 18; unsigned x19 = 19; unsigned x20 = 20;
  unsigned x21 = 21; unsigned x22 = 22; unsigned x23 = 23;
  unsigned x24 = 24; unsigned x25 = 25; unsigned x26 = 26;
  unsigned x27 = 27; unsigned x28 = 28; unsigned x29 = 29;
  unsigned x30 = 30; unsigned x31 = 31; unsigned x32 = 32;
  unsigned x33 = 33; unsigned x34 = 34; unsigned x35 = 35;
  unsigned x36 = 36; unsigned x37 = 37; unsigned x38 = 38;
  unsigned x39 = 39; unsigned x40 = 40; unsigned x41 = 41;
  unsigned x42 = 42; unsigned x43 = 43; unsigned x44 = 44;
  unsigned x45 = 45; unsigned x46 = 46; unsigned x47 = 47;
  unsigned x48 = 48; unsigned x49 = 49;
  while (__VERIFIER_nondet_uint()) {
    unsigned d = __VERIFIER_nondet_uint();
    x0 += 1 * d; x1 += 2 * d; x2 += 3 * d; x3 += 1 * d; x4 += 2 * d;
    x5 += 3 * d; x6 += 1 * d; x7 += 2 * d; x8 += 3 * d; x9 += 1 * d;
    x10 += 2 * d; x11 += 3 * d; x12 += 1 * d; x13 += 2 * d; x14 += 3 * d;
    x15 += 1 * d; x16 += 2 * d; x17 += 3 * d; x18 += 1 * d; x19 += 2 * d;
    x20 += 3 * d; x21 += 1 * d; x22 += 2 * d; x23 += 3 * d; x24 += 1 * d;
    x25 += 2 * d; x26 += 3 * d; x27 += 1 * d; x28 += 2 * d; x29 += 3 * d;
    x30 += 1 * d; x31 += 2 * d; x32 += 3 * d; x33 += 1 * d; x34 += 2 * d;
    x35 += 3 * d; x36 += 1 * d; x37 += 2 * d; x38 += 3 * d; x39 += 1 * d;
    x40 += 2 * d; x41 += 3 * d; x42 += 1 * d; x43 += 2 * d; x44 += 3 * d;
    x45 += 1 * d; x46 += 2 * d; x47 += 3 * d; x48 += 1 * d; x49 += 2 * d;
  }
  if (x3 - x0 != 3 || x4 - x1 != 3 || x5 - x2 != 3 || x6 - x0 != 6 ||
      x7 - x1 != 6 || x8 - x2 != 6 || x9 - x0 != 9 || x10 - x1 != 9 ||
      x11 - x2 != 9 || x12 - x0 != 12 || x13 - x1 != 12 || x14 - x2 != 12 ||
      x15 - x0 != 15 || x16 - x1 != 15 || x17 - x2 != 15 || x18 - x0 != 18 ||
      x19 - x1 != 18 || x20 - x2 != 18 || x21 - x0 != 21 || x22 - x1 != 21 ||
      x23 - x2 != 21 || x24 - x0 != 24 || x25 - x1 != 24 || x26 - x2 != 24 ||
      x27 - x0 != 27 || x28 - x1 != 27 || x29 - x2 != 27 || x30 - x0 != 30 ||
      x31 - x1 != 30 || x32 - x2 != 30 || x33 - x0 != 33 || x34 - x1 != 33 ||
      x35 - x2 != 33 || x36 - x0 != 36 || x37 - x1 != 36 || x38 - x2 != 36 ||
      x39 - x0 != 39 || x40 - x1 != 39 || x41 - x2 != 39 || x42 - x0 != 42 ||
      x43 - x1 != 42 || x44 - x2 != 42 || x45 - x0 != 45 || x46 - x1 != 45 ||
      x47 - x2 != 45 || x48 - x0 != 48 || x49 - x1 != 48)
    reach_error();
  return 0;
}
