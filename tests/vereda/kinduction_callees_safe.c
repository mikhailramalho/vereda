// RUN: -m32 --k-induction --max-k-step 8
// RUN: -m64 --k-induction --max-k-step 8
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction at bound 1
// EXPECT-NOT: VERIFICATION FAILED
// Both callee exits need induction. The wrapper preserves arguments and locals.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
static unsigned count(unsigned limit) {
  unsigned i = 0;
  while (i < limit)
    i += __VERIFIER_nondet_uint() & 1;
  __VERIFIER_assert(i == limit);
  return i;
}
static unsigned second(unsigned start) {
  unsigned i = start;
  while (i < 400)
    i += __VERIFIER_nondet_uint() & 1;
  __VERIFIER_assert(i == 400);
  return i;
}
static unsigned wrapper(unsigned limit) {
  unsigned saved = limit + 7;
  unsigned a = count(limit);
  unsigned b = second(a);
  __VERIFIER_assert(saved == limit + 7 && a == limit && b == 400);
  return b;
}
int main(void) {
  __VERIFIER_assert(wrapper(200) == 400);
}
