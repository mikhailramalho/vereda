// RUN: -m32 --unwind 8 --termination --prune-const-writes
// RUN: -m64 --unwind 8 --termination --prune-const-writes
// EXPECT: ^FAILED CHECK: non-termination$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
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
