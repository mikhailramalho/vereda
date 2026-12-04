// The check distinguishes code, data and null in one symbolic call.
// RUN: --multi-property
// EXPECT: main.null-pointer-dereference.1
// EXPECT: Data object accessed with code type
// EXPECT: ^VERIFICATION FAILED$
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int data;
static int target(void) { return 7; }
int main(void) {
  unsigned mode = __VERIFIER_nondet_uint();
  __VERIFIER_assume(mode <= 2);
  int (*f)(void) = mode == 0 ? target : mode == 1 ? (int (*)(void))&data : 0;
  int r = f();
  if (mode == 0)
    __VERIFIER_assert(r == 7);
}
