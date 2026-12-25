// RUN: -m32 --property unreach-call
// RUN: -m64 --property unreach-call
// EXPECT: ^FALSE_REACH$
// The program reads the retained slot only through another private table.
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
extern int w __attribute__((weak));
static const __UINTPTR_TYPE__ slot __attribute__((used)) = (__UINTPTR_TYPE__)&w;
static const __UINTPTR_TYPE__ other = 1;
static const __UINTPTR_TYPE__ *const table[] __attribute__((used)) = {&slot, &other};
int main(void) {
  unsigned i = (unsigned)__VERIFIER_nondet_int() & 1;
  if (!*table[i])
    reach_error();
}
