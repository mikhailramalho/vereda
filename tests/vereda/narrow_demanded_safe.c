// RUN: -m32 --dump-ir-too
// RUN: -m64 --dump-ir-too
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: zext i16 .* to i32, !dbg
// EXPECT-NOT: sext i16
extern short __VERIFIER_nondet_short(void);
extern void __VERIFIER_assert(int);

static unsigned repeated_high_byte(short seed) {
  int extended = seed;
  return (extended & 65280u) | (((unsigned)extended >> 8) & 255u);
}
int main(void) {
  short seed = __VERIFIER_nondet_short();
  unsigned actual = repeated_high_byte(seed);
  unsigned expected = ((unsigned short)seed >> 8) * 257u;
  __VERIFIER_assert(actual == expected);
  return 0;
}
