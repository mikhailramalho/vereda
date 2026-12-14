// RUN: -m32 --property=valid-memsafety --max-k-step=1
// RUN: -m32 --property=valid-memcleanup --max-k-step=1
// RUN: -m64 --property=valid-memsafety --max-k-step=1
// RUN: -m64 --property=valid-memcleanup --max-k-step=1
// EXPECT: Memory safety follows from fixed stack or local global objects
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: VERIFICATION UNKNOWN
extern int __VERIFIER_nondet_int(void);
static volatile unsigned value;
static volatile unsigned char bytes[8] = {1, 2, 3};
static unsigned step(unsigned x) {
  bytes[4] = (unsigned char)x;
  return value + bytes[4];
}
int main(void) {
  do { value = step(value); } while (__VERIFIER_nondet_int());
  return 0;
}
// Vereda: unmet EXPECT: Memory safety follows from fixed stack or local global objects
// MODE: FUTURE
// Vereda: verdict UNKNOWN
