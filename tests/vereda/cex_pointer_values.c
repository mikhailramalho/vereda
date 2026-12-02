// The counterexample names a pointer's value as C writes it (#525): the
// address of a named variable, element or member, outermost for a void *,
// a function, an address outside the program, or NULL.
// RUN: --unwind 2
// EXPECT: ^  sink\[0\] = &x;$
// EXPECT: ^  sink\[1\] = &s\.f\[1\];$
// EXPECT: ^  sink\[2\] = &s;$
// EXPECT: ^  sink\[3\] = &g;$
// EXPECT: ^  sink\[4\] = &gs\.f;$
// EXPECT: ^  t\.p = &gs\.a;$
// EXPECT: ^  sink\[5\] = &y;$
// EXPECT: ^  fps\[1\] = inc;$
// EXPECT: ^  sink\[6\] = \(void \*\)0x40;$
// EXPECT: ^  sink\[7\] = NULL;$
// EXPECT: ^VERIFICATION FAILED$
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);
struct S { int a; int f[2]; };
struct T { struct S s; int *p; };
int g;
struct S gs;
void *sink[8];
struct T t;
static int inc(int x) { return x + 1; }
int (*fps[2])(int);
static void f(void) {
  int y;
  sink[5] = &y;
}
int main(void) {
  int x = __VERIFIER_nondet_int();
  struct S s;
  sink[0] = &x;
  sink[1] = &s.f[1];
  sink[2] = &s;
  sink[3] = &g;
  sink[4] = &gs.f[0];
  t.p = &gs.a;
  f();
  fps[1] = inc;
  sink[6] = (void *)0x40;
  sink[7] = 0;
  __VERIFIER_assert(x != 3);
  return 0;
}
