// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: no body for function
// InstCombine rewrites these library calls into others (pow to sqrt or
// exp2, printf to puts or putchar, sqrt to sqrtf, ...) after the models are
// linked; every call it leaves must still have a body or an intrinsic.
#include <math.h>
#include <stdio.h>
#include <string.h>
void reach_error(void) { __builtin_trap(); }
int main(void) {
  volatile double three = 3, minus_three = -3, one_half = 1.5, eight = 8, ten = 10;
  volatile float four_f = 4;
  volatile unsigned i = 1;
  double four = 4;
  if (!(copysign(three, -1.0) == -3)) reach_error();
  if (!(fabs(minus_three) == 3)) reach_error();
  if (!(ldexp(one_half, 3) == 12)) reach_error();
  if (!(pow(eight, 1.0 / 3.0) >= 1)) reach_error();
  if (!isnan(pow(-2.0, 0.5))) reach_error();
  if (!(pow(four, 0.5) == 2)) reach_error();
  if (!(pow(2.0, ten) == 1024)) reach_error();
  if (!(powl(2.0L, 100.0L) == 0x1p100L)) reach_error();
  printf("late call\n");
  printf("x");
  if (!(strlen("late call\n") == 10)) reach_error();
  if (printf("") != 0) reach_error();
  if (!((float)sqrt((double)four_f) == 2)) reach_error();
  if (!(strlen(&"abcd"[i]) == 3)) reach_error();
  return 0;
}
