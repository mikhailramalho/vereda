// RUN: -m32 --explicit-state-search --property unreach-call --max-k-step 3
// RUN: -m64 --explicit-state-search --property unreach-call --max-k-step 3
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: ^TRUE$
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int main(void) {
  unsigned state = 0;
  for (;;) {
    unsigned x = __VERIFIER_nondet_uint();
    if (x < 3) reach_error();
    if (x > 3) return 0;
    state ^= 1;
    if (state > 1) reach_error();
  }
}
