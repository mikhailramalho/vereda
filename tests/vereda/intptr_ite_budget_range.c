// RUN: --unwind 1 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// EXPECT: ^VERIFICATION FAILED$
#include <stdint.h>
extern int __VERIFIER_nondet_int(void);
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
extern void __VERIFIER_assume(int);
int g = 7, h = 9;
int main(void) {
  // An unbounded offset can reach another exposed object. Recognizing g's
  // base is insufficient: this leaf still needs the range test.
  uintptr_t a = (uintptr_t)&g + __VERIFIER_nondet_uint();
  if (__VERIFIER_nondet_int()) a = (uintptr_t)&h;
  __VERIFIER_assume(a == (uintptr_t)&g || a == (uintptr_t)&h);
  if (*(int *)a == 9) reach_error();
}
