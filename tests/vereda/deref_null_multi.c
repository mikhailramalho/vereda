// RUN: --multi-property --unwind 2
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: \[main\.null-pointer-dereference\.1\] +line 14 +dereference failure: NULL pointer
// EXPECT: \[main\.null-pointer-dereference\.2\] +line 16 +dereference failure: NULL pointer
// EXPECT-NOT: null-pointer-dereference\.3
// Under --multi-property each null access is reported once: the reads of
// p->b and p->c, after the one of p->a, need no check of their own.
extern int __VERIFIER_nondet_int(void);
struct s { int a, b, c; };
int main(void) {
  struct s *p = 0;
  int *q = 0, x = 0;
  if (__VERIFIER_nondet_int())
    x = p->a + p->b + p->c;
  else
    *q = 1;
  return x;
}
