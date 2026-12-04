// Calling null fails before the later unknown callback can execute.
// RUN: --unwind 2
// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// EXPECT: main.null-pointer-dereference.1
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: call through a pointer to no function of the program
extern void __VERIFIER_assert(int);
extern int (*callback)(int);
static int one(void) { return 1; }
int main(void) {
  int (*f)(void) = 0;
  f();
  int r = callback(1);
  __VERIFIER_assert(one() == 1);
  __VERIFIER_assert(r == 0);
  return 0;
}
