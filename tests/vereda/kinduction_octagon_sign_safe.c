// RUN: -m32 --k-induction --max-k-step 5 -DU=uint8_t -DS=int8_t -DSIGNED_MAX=INT8_MAX
// RUN: -m64 --k-induction --max-k-step 5 -DU=uint8_t -DS=int8_t -DSIGNED_MAX=INT8_MAX
// RUN: -m32 --k-induction --max-k-step 5 -DU=uint16_t -DS=int16_t -DSIGNED_MAX=INT16_MAX
// RUN: -m64 --k-induction --max-k-step 5 -DU=uint16_t -DS=int16_t -DSIGNED_MAX=INT16_MAX
// RUN: -m32 --k-induction --max-k-step 5 -DU=uint32_t -DS=int32_t -DSIGNED_MAX=INT32_MAX
// RUN: -m64 --k-induction --max-k-step 5 -DU=uint32_t -DS=int32_t -DSIGNED_MAX=INT32_MAX
// RUN: -m32 --k-induction --max-k-step 5 -DU=uint64_t -DS=int64_t -DSIGNED_MAX=INT64_MAX
// RUN: -m64 --k-induction --max-k-step 5 -DU=uint64_t -DS=int64_t -DSIGNED_MAX=INT64_MAX
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdint.h>
extern void __VERIFIER_assert(int);
extern unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  S x = SIGNED_MAX - 2;
  while (__VERIFIER_nondet_uint()) {
    // The addition is unsigned. Conversion back preserves the low bits.
    x = (S)((U)x + 6u);
  }
  __VERIFIER_assert((U)x % 2 == 1);
  return 0;
}
