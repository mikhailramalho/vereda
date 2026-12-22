// One wrong expected value per CASE; late_libcall.c has the right ones.
// RUN: -m32 -DCASE=1 --property-file %S/properties/unreach-call.prp
// RUN: -m64 -DCASE=1 --property-file %S/properties/unreach-call.prp
// RUN: -m32 -DCASE=2 --property-file %S/properties/unreach-call.prp
// RUN: -m64 -DCASE=2 --property-file %S/properties/unreach-call.prp
// RUN: -m32 -DCASE=3 --property-file %S/properties/unreach-call.prp
// RUN: -m64 -DCASE=3 --property-file %S/properties/unreach-call.prp
// RUN: -m32 -DCASE=4 --property-file %S/properties/unreach-call.prp
// RUN: -m64 -DCASE=4 --property-file %S/properties/unreach-call.prp
// RUN: -m32 -DCASE=5 --property-file %S/properties/unreach-call.prp
// RUN: -m64 -DCASE=5 --property-file %S/properties/unreach-call.prp
// RUN: -m32 -DCASE=6 --property-file %S/properties/unreach-call.prp
// RUN: -m64 -DCASE=6 --property-file %S/properties/unreach-call.prp
// RUN: -m32 -DCASE=7 --property-file %S/properties/unreach-call.prp
// RUN: -m64 -DCASE=7 --property-file %S/properties/unreach-call.prp
// RUN: -m32 -DCASE=8 --property-file %S/properties/unreach-call.prp
// RUN: -m64 -DCASE=8 --property-file %S/properties/unreach-call.prp
// RUN: -m32 -DCASE=9 --property-file %S/properties/unreach-call.prp
// RUN: -m64 -DCASE=9 --property-file %S/properties/unreach-call.prp
// RUN: -m32 -DCASE=10 --property-file %S/properties/unreach-call.prp
// RUN: -m64 -DCASE=10 --property-file %S/properties/unreach-call.prp
// RUN: -m32 -DCASE=11 --property-file %S/properties/unreach-call.prp
// RUN: -m64 -DCASE=11 --property-file %S/properties/unreach-call.prp
// RUN: -m32 -DCASE=12 --property-file %S/properties/unreach-call.prp
// RUN: -m64 -DCASE=12 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: no body for function
#include <math.h>
#include <stdio.h>
#include <string.h>
void reach_error(void) { __builtin_trap(); }
int main(void) {
  volatile double three = 3, minus_three = -3, one_half = 1.5, eight = 8, ten = 10;
  volatile float four_f = 4;
  volatile unsigned i = 1;
  double four = 4;
#if CASE == 1
  if (copysign(three, -1.0) != 3) reach_error();
#elif CASE == 2
  if (fabs(minus_three) != -3) reach_error();
#elif CASE == 3
  if (ldexp(one_half, 3) != 13) reach_error();
#elif CASE == 4
  if (pow(eight, 1.0 / 3.0) != -2) reach_error();
#elif CASE == 5
  if (pow(-2.0, 0.5) != 0.0) reach_error();
#elif CASE == 6
  if (pow(four, 0.5) != 3) reach_error();
#elif CASE == 7
  if (pow(2.0, ten) != 2048) reach_error();
#elif CASE == 8
  if (powl(2.0L, 100.0L) != 0x1p101L) reach_error();
#elif CASE == 9
  printf("late call\n");
  printf("x");
  if (strlen("late call\n") != 11) reach_error();
#elif CASE == 10
  if (printf("") != 1) reach_error();
#elif CASE == 11
  if ((float)sqrt((double)four_f) != 3) reach_error();
#elif CASE == 12
  if (strlen(&"abcd"[i]) != 4) reach_error();
#endif
  return 0;
}
