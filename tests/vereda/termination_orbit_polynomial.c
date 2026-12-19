// RUN: -m32 --property termination --max-k-step 1
// RUN: -m64 --property termination --max-k-step 1
// EXPECT: ^TRUE$
extern unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  unsigned x = __VERIFIER_nondet_uint();
  unsigned limit = __VERIFIER_nondet_uint() & 65535;
  while (x * x * x <= limit)
    x += 3;
}
