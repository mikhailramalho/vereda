// RUN: -m32 --property unreach-call
// RUN: -m64 --property unreach-call
// EXPECT: ^FALSE_REACH$
// A function takes the retained slot's address and another one reads it.
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
extern int w __attribute__((weak));
static const __UINTPTR_TYPE__ slot __attribute__((used)) = (__UINTPTR_TYPE__)&w;
static int missing(const __UINTPTR_TYPE__ *p) { return !*p; }
int main(void) {
  if (missing(&slot))
    reach_error();
}
