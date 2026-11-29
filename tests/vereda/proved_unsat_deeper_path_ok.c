// As proved_unsat_deeper_path.c, but the assertion holds on every path, the
// deeper ones included, so incremental BMC proves it once the loop is unwound.
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);

int main(void) {
  int i = 0;
  while (i < 9 && __VERIFIER_nondet_int())
    i++;
  __VERIFIER_assert(i <= 9);
  return 0;
}
