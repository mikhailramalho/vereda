// RUN: -m32 --property termination --max-k-step 1
// RUN: -m64 --property termination --max-k-step 1
// EXPECT: ^TRUE$
// The product is even. The reachable exit bytes are 252 and 254.
extern unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  unsigned char x = __VERIFIER_nondet_uint();
  while ((unsigned char)(x * 6) <= 250)
    x += 7;
}
