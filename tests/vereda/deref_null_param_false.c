// RUN: --unwind 2
// RUN: -m32 --unwind 2
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: \[get\.null-pointer-dereference\.1\] +line 9 +dereference failure: NULL pointer
// A field read through a parameter that may be null fails in the callee.
extern int __VERIFIER_nondet_int(void);
struct s { int a, b; };
static int get(struct s *q) {
  return q->b;
}
int main(void) {
  struct s v = {1, 2};
  struct s *p = __VERIFIER_nondet_int() ? &v : 0;
  return get(p);
}
