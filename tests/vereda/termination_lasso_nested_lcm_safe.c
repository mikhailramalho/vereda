// RUN: -m32 --unwind 8 --termination --prune-const-writes
// RUN: -m64 --unwind 8 --termination --prune-const-writes
// EXPECT: ^(VERIFICATION SUCCESSFUL|(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding))$
// EXPECT-NOT: ^FAILED CHECK: non-termination$
// Inner-loop exit visits repeat x while the outer-loop live-in y changes.
extern unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  unsigned x = __VERIFIER_nondet_uint(), y = __VERIFIER_nondet_uint();
  if (x != 65535 || y != 32768) return 0;
  while (x != y) {
    while (x > y) x -= y;
    while (y > x) y -= x;
  }
  return 0;
}
