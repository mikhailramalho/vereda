// RUN: -m32 -DINDEX=PRODUCT --k-induction --max-k-step 3 --ub-pointer-check=false --property unreach-call
// RUN: -m64 -DINDEX=PRODUCT --k-induction --max-k-step 3 --ub-pointer-check=false --property unreach-call
// RUN: -m64 -DINDEX=BITS --k-induction --max-k-step 3 --ub-pointer-check=false --property unreach-call
// RUN: -m64 -DINDEX=QUOTIENT --k-induction --max-k-step 3 --ub-pointer-check=false --property unreach-call
// RUN: -m64 -DINDEX=SUM --k-induction --max-k-step 3 --ub-pointer-check=false --property unreach-call
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
//
// Every index can be 65, so a write can reach the array through the
// last slot.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
#define PRODUCT (x % 6) * (y % 14)
#define BITS (x & 1) | ((y & 1) << 6)
#define QUOTIENT x % 660 / 10
#define SUM x % 33 + y % 34
int target, other[65];
int *table[66] = {[0 ... 64] = &target, [65] = &other[0]};

int main(void) {
  for (;;) {
    unsigned x = __VERIFIER_nondet_uint(), y = __VERIFIER_nondet_uint();
    unsigned i = INDEX;
    *table[i] = 1;
    if (other[0])
      reach_error();
  }
}
