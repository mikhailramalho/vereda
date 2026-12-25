// RUN: -m32 --property termination --unwind 12
// RUN: -m64 --property termination --unwind 12
// EXPECT: ^TRUE$
// EXPECT-NOT: ^FALSE_TERMINATION$
// The twin of termination_lasso_global_bool_false that always ends: seen
// stays 1, so every turn takes one from n.
extern int __VERIFIER_nondet_int(void);
_Bool flag, seen = 1;
int main(void) {
  unsigned n = (unsigned)__VERIFIER_nondet_int() & 15u;
  while (n != 0) {
    flag = !flag;
    if (flag || seen)
      n = n - 1;
  }
  return 0;
}
