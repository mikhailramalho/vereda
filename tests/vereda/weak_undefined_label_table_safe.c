// A table of label addresses next to an undefined weak symbol.
// RUN: --incremental-bmc --k-induction --property unreach-call
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
extern int w __attribute__((weak));
int main(void) {
  static void *table[] = {&&first, &&second};
  int null = &w == 0;
  goto *table[__VERIFIER_nondet_int() & 1];
first:
  if (null != (&w == 0))
    reach_error();
second:
  return 0;
}
