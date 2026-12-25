// RUN: --property termination --max-k-step 6
// EXPECT: ^VERIFICATION (SUCCESSFUL|UNKNOWN)
// EXPECT-NOT: FALSE_TERMINATION
// The twin of recurrent_locals_record_false.c with an even distance: the loop
// ends, for some inputs only after x wraps around.
extern int __VERIFIER_nondet_int(void);
extern unsigned __VERIFIER_nondet_uint(void);
struct range { int lo, hi; };
int main(void) {
  struct range s;
  s.lo = __VERIFIER_nondet_int() & ~1;
  s.hi = __VERIFIER_nondet_int() & ~1;
  if (s.hi > 7) {
    unsigned x = (unsigned)s.lo;
    while (x != (unsigned)s.hi)
      x += 2u;
  }
  return 0;
}
