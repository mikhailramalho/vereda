// C17 6.5.8p5 defines <, <=, > and >= on pointers into one object, one past
// its end included, so neither comparison here is a same-object violation:
// one into an array and its end, one between members of a struct.
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: same-object
extern void __VERIFIER_assert(int);
extern void __VERIFIER_assume(int);
extern int __VERIFIER_nondet_int(void);

struct s { int a; char b[3]; };

int main(void) {
  int a[4];
  int i = __VERIFIER_nondet_int();
  __VERIFIER_assume(i >= 0 && i <= 4);
  int *p = a + i, *end = a + 4;
  __VERIFIER_assert(p <= end);
  struct s v;
  __VERIFIER_assert((char *)&v.a < v.b + 3);
  return 0;
}
