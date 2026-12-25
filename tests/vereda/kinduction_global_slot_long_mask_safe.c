// RUN: -m32 --k-induction --max-k-step 1 --ub-pointer-check=false --property unreach-call
// RUN: -m64 --k-induction --max-k-step 1 --ub-pointer-check=false --property unreach-call
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
//
// The index comes from a long expression, but its last operation alone
// keeps the write away from the last slot.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int target, other[2];
int *table[] = {[0 ... 3] = &target, [4] = other};

int main(void) {
  for (;;) {
    unsigned h = __VERIFIER_nondet_uint(), g = __VERIFIER_nondet_uint();
    h ^= h << 1; h += g;
    h ^= h << 2; h += g;
    h ^= h << 3; h += g;
    h ^= h << 4; h += g;
    h ^= h << 5; h += g;
    h ^= h << 6; h += g;
    h ^= h << 7; h += g;
    h ^= h << 8; h += g;
    h ^= h << 9; h += g;
    h ^= h << 10; h += g;
    h ^= h << 11; h += g;
    h ^= h << 12; h += g;
    h ^= h << 13; h += g;
    h ^= h << 1; h += g;
    h ^= h << 2; h += g;
    h ^= h << 3; h += g;
    h ^= h << 4; h += g;
    h ^= h << 5; h += g;
    h ^= h << 6; h += g;
    h ^= h << 7; h += g;
    h ^= h << 8; h += g;
    h ^= h << 9; h += g;
    h ^= h << 10; h += g;
    h ^= h << 11; h += g;
    h ^= h << 12; h += g;
    h ^= h << 13; h += g;
    h ^= h << 1; h += g;
    h ^= h << 2; h += g;
    h ^= h << 3; h += g;
    h ^= h << 4; h += g;
    h ^= h << 5; h += g;
    h ^= h << 6; h += g;
    h ^= h << 7; h += g;
    h ^= h << 8; h += g;
    h ^= h << 9; h += g;
    h ^= h << 10; h += g;
    h ^= h << 11; h += g;
    h ^= h << 12; h += g;
    h ^= h << 13; h += g;
    h ^= h << 1; h += g;
    h ^= h << 2; h += g;
    h ^= h << 3; h += g;
    h ^= h << 4; h += g;
    h ^= h << 5; h += g;
    h ^= h << 6; h += g;
    h ^= h << 7; h += g;
    h ^= h << 8; h += g;
    h ^= h << 9; h += g;
    h ^= h << 10; h += g;
    h ^= h << 11; h += g;
    h ^= h << 12; h += g;
    h ^= h << 13; h += g;
    h ^= h << 1; h += g;
    h ^= h << 2; h += g;
    h ^= h << 3; h += g;
    h ^= h << 4; h += g;
    h ^= h << 5; h += g;
    h ^= h << 6; h += g;
    h ^= h << 7; h += g;
    h ^= h << 8; h += g;
    *table[h & 3] = 1;
    if (other[__VERIFIER_nondet_uint() & 1])
      reach_error();
  }
}
