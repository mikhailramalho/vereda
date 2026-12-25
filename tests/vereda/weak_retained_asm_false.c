// RUN: -m64 --property unreach-call
// EXPECT: ^FALSE_REACH$
// Inline assembly reads the retained slot by name, without a use in the IR.
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
extern int w __attribute__((weak));
static const __UINTPTR_TYPE__ slot __attribute__((used)) = (__UINTPTR_TYPE__)&w;
int main(void) {
  __UINTPTR_TYPE__ value;
  __asm__ volatile("movq slot(%%rip), %0" : "=r"(value));
  if (!value)
    reach_error();
}
