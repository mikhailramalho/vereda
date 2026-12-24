// RUN: -m32 --property unreach-call --k-induction --max-k-step 3
// RUN: -m64 --property unreach-call --k-induction --max-k-step 3
// RUN: -m32 --property unreach-call --k-induction --max-k-step 3 -DCHOICE
// RUN: -m64 --property unreach-call --k-induction --max-k-step 3 -DCHOICE
// RUN: -m32 --property unreach-call --k-induction --max-k-step 3 -DLOW
// RUN: -m64 --property unreach-call --k-induction --max-k-step 3 -DLOW
// RUN: -m32 --property unreach-call --k-induction --max-k-step 3 -DMIXED
// RUN: -m64 --property unreach-call --k-induction --max-k-step 3 -DMIXED
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Each step multiplies the residual by a fresh input. LOW checks only
// the retained bits. CHOICE keeps the selector fixed across iterations.
#ifndef EXTRA
#define EXTRA 0
#endif
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int main(void) {
  unsigned x = __VERIFIER_nondet_uint(), y = __VERIFIER_nondet_uint();
  unsigned a = __VERIFIER_nondet_uint(), b = __VERIFIER_nondet_uint();
  unsigned c = __VERIFIER_nondet_uint(), pick = __VERIFIER_nondet_uint();
#ifdef MIXED
  unsigned sum = ((x * y + a) << 3) + b + c;
#else
  unsigned sum = x * y;
#endif
  while (__VERIFIER_nondet_uint()) {
#if defined(CHOICE)
    if ((pick ? sum : b) != (pick ? x * y : b))
#elif defined(LOW)
    if ((sum << 3) != ((x * y) << 3))
#elif defined(MIXED)
    if (sum != ((x * y + a) << 3) + b + c)
#else
    if (sum != x * y)
#endif
      reach_error();
    unsigned z = __VERIFIER_nondet_uint();
    x = x * z + 1;
    a *= z;
    b *= z;
    c *= z;
#ifdef MIXED
    sum = sum * z + (y << 3) + EXTRA;
#else
    sum = sum * z + y + EXTRA;
#endif
  }
}
