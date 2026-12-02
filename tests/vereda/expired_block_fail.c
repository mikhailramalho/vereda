// RUN: --multi-property
// EXPECT: ^  dereference failure: accessed expired variable pointer `a'$
// EXPECT: FAILED +\[main\.expired-pointer-dereference\.1\]  line 15
// EXPECT: ^VERIFICATION FAILED$
// A pointer to a local read after the block declaring it ended.
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int *p;
  {
    int a = 1;
    p = &a;
    if (__VERIFIER_nondet_int())
      return *p;
  }
  return *p;
}
