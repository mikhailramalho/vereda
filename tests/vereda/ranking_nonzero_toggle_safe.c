// RUN: -m32 --property termination --max-k-step 4
// RUN: -m64 --property termination --max-k-step 4
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Sign-alternating step d = 1, -1, 1, -1, ... is never zero; joining +1 and -1
// must not invent zero in EntrySigns.
extern int __VERIFIER_nondet_int(void);

int main(void) {
  int x = __VERIFIER_nondet_int();
  int d = 1;
  while (x > 0) {
    if (d != 0)
      x--;
    d = -d;
  }
  return 0;
}
