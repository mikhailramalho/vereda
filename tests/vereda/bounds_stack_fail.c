// A read one element past a local array fails, worded as ESBMC's check for
// an array; the elements below it pass.
// RUN: -m64
// RUN: -m32
// EXPECT: ^  FAILED       \[main\.array-bounds-violated\.1\]  line 15  dereference failure: array bounds violated$
// EXPECT: ^VERIFICATION FAILED$
extern unsigned __VERIFIER_nondet_uint(void);

int main(void) {
  int a[4] = {1, 2, 3, 4};
  unsigned i = __VERIFIER_nondet_uint();
  if (i > 4)
    return 0;
  int r = 0;
  r = a[i];
  return r;
}
