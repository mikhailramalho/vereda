// Nothing defines w, so its address may be null (#2638).
// RUN: --incremental-bmc --k-induction
// EXPECT: ^VERIFICATION FAILED$
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
extern int w __attribute__((weak));
static int s;
int main(void) {
  while (__VERIFIER_nondet_int()) {
    s = 1;
    if (&w == 0 && s == 1)
      reach_error();
    s = 0;
  }
  return 0;
}
