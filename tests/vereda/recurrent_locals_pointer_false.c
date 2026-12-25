// RUN: --property termination --max-k-step 6
// EXPECT: ^FALSE_TERMINATION$
// The loop reads and writes a local through a pointer to it.
extern int __VERIFIER_nondet_int(void);
extern unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  int v = __VERIFIER_nondet_int();
  int *p = &v;
  if (*p > 7) {
    unsigned x = (unsigned)*p;
    while (x != 0u)
      x -= 2u;
  }
  return 0;
}
