// RUN: -m32 -DINDEX=PRODUCT --k-induction --max-k-step 1 --ub-pointer-check=false --property unreach-call
// RUN: -m64 -DINDEX=PRODUCT --k-induction --max-k-step 1 --ub-pointer-check=false --property unreach-call
// RUN: -m64 -DINDEX=BITS --k-induction --max-k-step 1 --ub-pointer-check=false --property unreach-call
// RUN: -m64 -DINDEX=QUOTIENT --k-induction --max-k-step 1 --ub-pointer-check=false --property unreach-call
// RUN: -m64 -DINDEX=SUM --k-induction --max-k-step 1 --ub-pointer-check=false --property unreach-call
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
//
// Every index stays below 65, so no write reaches the array through the
// last slot.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
#define PRODUCT (x % 5) * (y % 17)
#define BITS (x & 31) | ((y & 1) << 5)
#define QUOTIENT x % 650 / 10
#define SUM x % 33 + y % 33
int target, other[65];
int *table[66] = {[0 ... 64] = &target, [65] = &other[0]};

int main(void) {
  for (;;) {
    unsigned x = __VERIFIER_nondet_uint(), y = __VERIFIER_nondet_uint();
    unsigned i = INDEX;
    *table[i] = 1;
    if (other[i])
      reach_error();
  }
}
