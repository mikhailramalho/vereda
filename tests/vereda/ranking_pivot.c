// RUN: -m32 --property termination --max-k-step 1
// RUN: -m64 --property termination --max-k-step 1
// RUN: -m32 -DUNSIGNED --property termination --max-k-step 1
// RUN: -m64 -DUNSIGNED --property termination --max-k-step 1
// RUN: -m32 -DPHASE --property termination --max-k-step 1
// RUN: -m64 -DPHASE --property termination --max-k-step 1
// RUN: -m32 -DCELL --property termination --max-k-step 1
// RUN: -m64 -DCELL --property termination --max-k-step 1
// EXPECT: ^TRUE$
// The target can be at either extreme. In the phased case each change
// of x resets y. Once x reaches the target, only y moves towards zero.
extern int __VERIFIER_nondet_int(void);
#ifdef UNSIGNED
typedef unsigned word;
#else
typedef int word;
#endif
int main(void) {
  word pivot = __VERIFIER_nondet_int();
#ifdef CELL
  word *p = __builtin_alloca(sizeof(word));
#define x (*p)
#else
  word x;
#endif
  x = __VERIFIER_nondet_int();
#ifdef PHASE
  word y = __VERIFIER_nondet_int();
  while (x != pivot || y != 0) {
    if (x == pivot) {
      y = y > 0 ? y - 1 : y + 1;
      continue;
    }
    y = __VERIFIER_nondet_int();
#else
  while (x != pivot) {
#endif
    x = x > pivot ? x - 1 : x + 1;
  }
}
