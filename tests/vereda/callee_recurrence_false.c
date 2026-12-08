// RUN: -m32 --k-induction --max-k-step 12
// RUN: -m64 --k-induction --max-k-step 12
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// As callee_recurrence_safe.c, but the assertion fails once i reaches 6.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_error(void);
static unsigned initial = 5;
static void run(unsigned seed) {
  unsigned i = 0, j = seed;
  while (__VERIFIER_nondet_uint()) {
    i++;
    j += 2;
  }
  if (j == 2 * i + seed && i >= 6)
    __VERIFIER_error();
}

static void caller(void) { run(initial); }
int main(void) { initial = 11; caller(); }
