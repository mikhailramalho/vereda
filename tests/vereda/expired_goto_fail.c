// RUN: --unwind 4
// EXPECT: dereference failure: accessed expired variable pointer
// EXPECT: ^VERIFICATION FAILED$
// A goto leaves the block; the local is then read through a pointer kept in a global.
extern int __VERIFIER_nondet_int(void);
int *keep;
int main(void) {
  {
    int l = 1;
    keep = &l;
    if (__VERIFIER_nondet_int())
      goto out;
    l = 2;
  }
  return 0;
out:
  return *keep - 1;
}
