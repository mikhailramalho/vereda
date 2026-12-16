// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: null pointer passed as argument
void use(int *a, int *b) __attribute__((nonnull(2)));
void use(int *a, int *b) {}
void other(int *a, int *b) {}
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int x, n = __VERIFIER_nondet_int();
  void (*fp)(int *, int *) = n ? use : other;
  fp(0, n ? &x : 0);
}
