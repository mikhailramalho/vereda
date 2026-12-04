// Comparing pointers into two locals with < is undefined (C17 6.5.8p5):
// ESBMC's same-object check, with its id, wording and SAME-OBJECT line.
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^  FAILED +\[main\.same-object-violation\.1\]  line 13  Relational comparison between pointers is only valid for pointers to the same object$
// EXPECT: ^  SAME-OBJECT\(p, q\)$
extern int __VERIFIER_nondet_int(void);

int main(void) {
  int x, y[2];
  int *p = &x, *q = &y[1];
  if (__VERIFIER_nondet_int())
    q = &x;
  return p < q;
}
