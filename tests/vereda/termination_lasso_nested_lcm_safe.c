// RUN: -m32 --property termination --unwind 8
// RUN: -m64 --property termination --unwind 8
// EXPECT: ^(TRUE|UNKNOWN)$
// EXPECT-NOT: ^FALSE_TERMINATION$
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
