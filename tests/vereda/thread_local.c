// Without threads a _Thread_local variable is a single object: reads and
// writes through its name and through a pointer to it agree (#760).
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);

_Thread_local unsigned tl = 3;
static _Thread_local unsigned counter;

static unsigned *address(void) { return &tl; }

int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  tl += n;
  counter = n;
  unsigned *p = address();
  __VERIFIER_assert(*p == 3 + n);
  *p = 7;
  __VERIFIER_assert(tl == 7);
  __VERIFIER_assert(counter == n);
  return 0;
}
