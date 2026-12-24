// RUN: -m32 --property unreach-call --k-induction --max-k-step 3
// RUN: -m64 --property unreach-call --k-induction --max-k-step 3
// RUN: -m32 --property unreach-call --k-induction --max-k-step 3 -DCHOICE
// RUN: -m64 --property unreach-call --k-induction --max-k-step 3 -DCHOICE
// RUN: -m32 --property unreach-call --k-induction --max-k-step 3 -DLOW
// RUN: -m64 --property unreach-call --k-induction --max-k-step 3 -DLOW
// RUN: -m32 --property unreach-call --k-induction --max-k-step 3 -DMIXED
// RUN: -m64 --property unreach-call --k-induction --max-k-step 3 -DMIXED
// EXPECT: ^VERIFICATION FAILED$
// The extra 1 invalidates all four proposed equalities.
#define EXTRA 1
#include "kinduction_scaled_polynomial.c"
