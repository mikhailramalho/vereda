// RUN: -m32 --explicit-state-search --property unreach-call --max-k-step 3
// RUN: -m64 --explicit-state-search --property unreach-call --max-k-step 3
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: ^TRUE$
// EXPECT: Checking bound k = 2
// EXPECT-NOT: Checking bound k = 1
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
extern void reach_error(void);

int main(void) {
  unsigned state = 0;
  for (;;) {
    int x = __VERIFIER_nondet_int();
    __VERIFIER_assume(x <= 6 && (unsigned)x >= 2);
    if (x != 3) {
      if (state == 1 && (unsigned)x > 6 && x < 0) reach_error();
      return 0;
    }
    state ^= 1;
  }
}
