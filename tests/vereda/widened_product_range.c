// RUN: -m32 --ub-signed-overflow-check
// RUN: -m64 --ub-signed-overflow-check
// EXPECT: Walk time: .*\(0 checks,
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Each operation fits before there are any branch facts.
extern int __VERIFIER_nondet_int(void);
__attribute__((noinline)) long long product(long long x, long long y) {
  return x * y - x;
}
int main(void) {
  long long a = __VERIFIER_nondet_int();
  long long b = __VERIFIER_nondet_int();
  return product(a, b);
}
