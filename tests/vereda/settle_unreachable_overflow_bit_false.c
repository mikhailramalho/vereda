// RUN: --overflow-check
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// Keep a checked unreachable after an explicit with-overflow operation.
#ifdef NATIVE
int __VERIFIER_nondet_int(void) { return 5; }
#else
extern int __VERIFIER_nondet_int(void);
#endif
int main(void) {
  int x = __VERIFIER_nondet_int(), r;
  if (__builtin_add_overflow(x, 1, &r))
    return 0;
  if (x == 5)
    __builtin_unreachable();
  return r;
}
