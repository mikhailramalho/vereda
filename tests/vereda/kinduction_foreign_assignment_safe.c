// RUN: -m32 --k-induction --max-k-step 5
// RUN: -m64 --k-induction --max-k-step 5
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction
extern void __VERIFIER_assert(int);
extern unsigned __VERIFIER_nondet_uint(void);
static unsigned y, initial, *first = &initial, *second = &initial;
void assign(unsigned **slot) { *slot = &y; }
void forward(unsigned **slot) { assign(slot); }
int main(void) {
  while (__VERIFIER_nondet_uint()) {
    if (__VERIFIER_nondet_uint())
      forward(&first);
    else
      forward(&second);
    if (*second < 3) ++*second;
    if (__VERIFIER_nondet_uint())
      __VERIFIER_assert(second == &initial || second == &y);
  }
}
