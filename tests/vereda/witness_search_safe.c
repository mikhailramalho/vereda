// RUN: -m32 --max-k-step 1 --property unreach-call
// RUN: -m64 --max-k-step 1 --property unreach-call
// EXPECT: Summarised 2 array loop
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);

int main(void) {
  int a[] = {0, 1, 2, 3, __VERIFIER_nondet_int(), 5, 0, 0};
  int start = 1 + (__VERIFIER_nondet_int() & 1);
  int i = start;
  while (a[i] != 0)
    ++i;
  int j = 6;
  while (a[++j] != 0) {}
  if (i != (a[4] == 0 ? 4 : 6) || j != 7)
    reach_error();
  return 0;
}
