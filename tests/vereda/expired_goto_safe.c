// RUN: --unwind 4
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A goto back to before the block enters it again: the pointer is set again before each read.
extern int __VERIFIER_nondet_int(void);
int *keep;
int main(void) {
  int n = 0, s = 0;
again: {
  int l = n;
  keep = &l;
  s += *keep;
  if (++n < 2)
    goto again;
}
  return s - 1;
}
