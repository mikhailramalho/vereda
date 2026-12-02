// An access past a scalar fails, worded as ESBMC's check for an object that
// is not an array: the int after x, through a pointer to it.
// RUN: -m64
// RUN: -m32
// EXPECT: ^  FAILED       \[main\.object-out-of-bounds\.1\]  line 14  dereference failure: Access to object out of bounds$
// EXPECT: ^VERIFICATION FAILED$
extern int __VERIFIER_nondet_int(void);

int main(void) {
  int x = 0;
  int *volatile p = &x;
  int k = __VERIFIER_nondet_int();
  if (k == 0 || k == 1)
    return p[k];
  return 0;
}
