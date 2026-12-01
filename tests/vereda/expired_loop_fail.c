// RUN: --multi-property --unwind 3
// EXPECT: FAILED +\[main\.expired-pointer-dereference\.1\]  line 13
// EXPECT: ^VERIFICATION FAILED$
// A loop's local is a new object in each iteration (C17 6.2.4p6): a pointer
// to the first iteration's x read in the second is expired (#676).
int main(void) {
  int *p = 0, r = 0;
  for (int i = 0; i < 2; i++) {
    int x = i;
    if (i == 0)
      p = &x;
    else
      r = *p;
  }
  return r;
}
