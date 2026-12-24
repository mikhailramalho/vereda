// RUN: -m32 --property termination --max-k-step 1
// RUN: -m64 --property termination --max-k-step 1
// EXPECT: ^TRUE$
// The counter product reaches 1234567 modulo the machine width.
extern unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  unsigned a = __VERIFIER_nondet_uint();
  while (a * a * a != 1234567)
    a += 7;
}
