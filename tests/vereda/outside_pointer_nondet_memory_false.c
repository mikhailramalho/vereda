// RUN: --property unreach-call --incremental-bmc
// EXPECT: ^VERIFICATION FAILED$
// __VERIFIER_nondet_memory gives any bytes, also those of an address kept inside.
void reach_error(void);
void __VERIFIER_nondet_memory(void *, unsigned long);
static int secret = 256;
static int *p = &secret;
int main(void) {
  if (p != &secret)
    return 0;
  int *q;
  __VERIFIER_nondet_memory(&q, sizeof q);
  if (q == &secret)
    reach_error();
  return 0;
}

#ifdef NATIVE // what the outside code may do
void __VERIFIER_nondet_memory(void *m, unsigned long n) { *(int **)m = p; }
#endif
