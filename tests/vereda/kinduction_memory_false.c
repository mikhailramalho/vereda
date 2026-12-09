// RUN: -m32 --k-induction --max-k-step 3
// RUN: -m64 --k-induction --max-k-step 3
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
static unsigned x;
static void advance(void) { x += 1; }
int main(void) {
  while (__VERIFIER_nondet_uint()) {
    __VERIFIER_assert(x % 2 == 0);
    advance();
  }
}
