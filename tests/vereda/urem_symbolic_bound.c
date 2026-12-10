// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Walk time: .*\(0 checks
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int main(void) {
  unsigned x = __VERIFIER_nondet_uint();
  unsigned divisor = (__VERIFIER_nondet_uint() & 7) + 1;
  if (x % divisor >= 8)
    reach_error();
}
