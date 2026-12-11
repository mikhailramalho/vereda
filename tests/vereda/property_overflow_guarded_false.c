// RUN: --property-file %S/properties/no-overflow.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FALSE_OVERFLOW$
// EXPECT-NOT: No overflow check is left
// As property_overflow_guarded.c, but the guard is i <= length - 1, which
// i == INT_MAX passes when length is INT_MAX + 1 as an unsigned: a range
// that reaches INT_MAX leaves the check on i + 1 in place, and it fails in
// the first iteration.
extern unsigned __VERIFIER_nondet_uint(void);
extern int __VERIFIER_nondet_int(void);

int main(void) {
  unsigned length = __VERIFIER_nondet_uint();
  int i = __VERIFIER_nondet_int();
  int sum = 0;
  if (length < 1)
    length = 1;
  for (; (unsigned)i <= length - 1; i++)
    sum ^= i;
  return sum != 0;
}
