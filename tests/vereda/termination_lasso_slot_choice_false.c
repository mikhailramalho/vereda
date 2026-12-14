// RUN: -m32 --property termination --unwind 8
// RUN: -m64 --property termination --unwind 8
// EXPECT: ^FALSE_TERMINATION$
// EXPECT-NOT: ^TRUE$
// A fresh choice may leave the cycle. Always choosing first repeats it.
extern unsigned __VERIFIER_nondet_uint(void);
unsigned first = 1, second;
unsigned *cursor = &first;
static unsigned step(void) {
  cursor = __VERIFIER_nondet_uint() ? &first : &second;
  return *cursor;
}
int main(void) {
  while (step()) {}
  return 0;
}
