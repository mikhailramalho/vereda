// RUN: --unwind 3
// RUN: --unwind 3 -DGOOD=1
// EXPECT: ^VERIFICATION FAILED$

extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);
static int g;
#ifndef GOOD
#define GOOD 0
#endif

// A user-defined exit can read memory. Both assertion variants can fail.
void exit(int status) {
  __VERIFIER_assert(g == GOOD);
  __builtin_unreachable();
}

int main(void) {
  if (__VERIFIER_nondet_int())
    g = 0;
  else
    g = 1;
  exit(0);
}
