// RUN: -m32 --property unreach-call --k-induction --max-k-step 1
// RUN: -m64 --property unreach-call --k-induction --max-k-step 1
// EXPECT: Summarised 1 array loop
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include "kinduction_polynomial_complement.c"
