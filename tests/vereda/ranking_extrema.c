// RUN: -m32 --property termination --max-k-step 1
// RUN: -m64 --property termination --max-k-step 1
// RUN: -m32 -DCELLS --property termination --max-k-step 1
// RUN: -m64 -DCELLS --property termination --max-k-step 1
// RUN: -m32 -DMAXIMUM --property termination --max-k-step 1
// RUN: -m64 -DMAXIMUM --property termination --max-k-step 1
// EXPECT: ^TRUE$
// One coordinate resets arbitrarily, but the smaller value decreases
// or, in the unsigned version, the larger value increases.
extern int __VERIFIER_nondet_int(void);
#ifdef MAXIMUM
typedef unsigned word;
#else
typedef int word;
#endif
int main(void) {
#ifdef CELLS
  word *a = __builtin_alloca(sizeof(word));
  word *b = __builtin_alloca(sizeof(word));
#define x (*a)
#define y (*b)
#else
  word x, y;
#endif
  x = __VERIFIER_nondet_int();
  y = __VERIFIER_nondet_int();
#ifdef MAXIMUM
  while (x < ~0u && y < ~0u) {
    word step = (x >= y ? x : y) + 1;
#else
  while (x > 0 && y > 0) {
    word step;
    if (x <= y)
      step = x - 1;
    else
      step = y - 1;
#endif
    if (__VERIFIER_nondet_int()) {
      x = step;
      y = __VERIFIER_nondet_int();
    } else {
      x = __VERIFIER_nondet_int();
      y = step;
    }
  }
}
