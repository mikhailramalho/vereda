// RUN: -m32 --property unreach-call
// RUN: -m64 --property unreach-call
// EXPECT: ^FALSE_REACH$
// A retained array that the program also reads still needs the null choice.
extern int w __attribute__((weak));
static const __UINTPTR_TYPE__ addresses[] __attribute__((used)) = {(__UINTPTR_TYPE__)&w, 1};
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
int main(void) {
  unsigned i = (unsigned)__VERIFIER_nondet_int() & 1;
  if (!addresses[i])
    reach_error();
}
