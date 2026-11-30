// Under --multi-property a path goes on past a reach_error call, even one
// on a branch the passes fold to always taken (#540).
// RUN: --multi-property
// EXPECT: ^  FAILED       \[main\.assertion\.1\]  line 13  reach_error$
// EXPECT: ^  FAILED       \[main\.assertion\.2\]  line 15  reach_error$
// EXPECT: ^VERIFICATION FAILED$
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
int main(void) {
  int one = 1;
  int x = __VERIFIER_nondet_int();
  if (one + one == 2)
    reach_error();
  if (x == 2)
    reach_error();
  return 0;
}
