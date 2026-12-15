// RUN: --unwind 1 --property unreach-call --witness -
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: unwinding assertion
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
int a[4];
int main(void) {
  for (int i = 0; i < 4; ++i) {
    if (__VERIFIER_nondet_int()) a[i] = 1; else a[i] = 2;
  }
  if (a[0] == 1 && a[3] == 2) reach_error();
  return 0;
}
