// RUN: -m32 --multi-property
// RUN: -m64 --multi-property
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: null pointer passed as argument
// EXPECT: ^Properties: 1 checked, 0 passed, 1 failed, 0 not checked$
#define REQUIRED(n) __attribute__((nonnull(n)))
void use(int *a, int *b) REQUIRED(2);
void use(int *a, int *b) {}
void other(int *a, int *b) {}
extern int __VERIFIER_nondet_int(void);
int main(void) {
  void (*fp)(int *, int *) = __VERIFIER_nondet_int() ? use : other;
  fp(0, 0);
}
