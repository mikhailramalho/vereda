// RUN: --property termination --max-k-step 6
// EXPECT: ^FALSE_TERMINATION$
// An odd distance between two fields of a struct is never closed in steps of
// two. The struct is read field by field.
extern int __VERIFIER_nondet_int(void);
extern unsigned __VERIFIER_nondet_uint(void);
struct range { int lo, hi; };
int main(void) {
  struct range s;
  s.lo = __VERIFIER_nondet_int();
  s.hi = __VERIFIER_nondet_int();
  if (s.hi > 7) {
    unsigned x = (unsigned)s.lo;
    while (x != (unsigned)s.hi)
      x += 2u;
  }
  return 0;
}
