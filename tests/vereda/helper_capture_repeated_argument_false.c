// RUN: -m32 --ub-pointer-check=false --multi-property
// RUN: -m64 --ub-pointer-check=false --multi-property
// EXPECT: ^  FAILED +\[main\.assertion\.2\]
// EXPECT: ^Properties: 2 checked, 1 passed, 1 failed, 0 not checked$
// EXPECT: ^VERIFICATION FAILED$
// The first buffer only reaches the unused parameter. Both occurrences
// of the second buffer must be followed, including the returned argument.
extern void retain(void *);
extern char *external_pointer(void);
extern void __VERIFIER_assert(int);

__attribute__((noinline)) static char *second(char *unused, char *p) {
  return p;
}

int main(void) {
  char private[8], shared[8], other[8];
  retain(second(private, other));
  retain(second(shared, shared));
  private[0] = shared[0] = 42;
  char *p = external_pointer();
  if (p)
    *p = 0;
  __VERIFIER_assert(private[0] == 42);
  __VERIFIER_assert(shared[0] == 42);
}
