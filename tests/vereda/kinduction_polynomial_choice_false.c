// RUN: -m32 --property unreach-call --k-induction --max-k-step 3
// RUN: -m64 --property unreach-call --k-induction --max-k-step 3
// EXPECT: ^VERIFICATION FAILED$
#define EXTRA 1
#include "kinduction_polynomial_choice.c"
