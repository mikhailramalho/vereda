// RUN: --property unreach-call --k-induction
// EXPECT: ^VERIFICATION FAILED$
// Let out in an earlier iteration, under k-induction.
void reach_error(void);
int __VERIFIER_nondet_int(void);
int opaque(int *);
int *get(void);
static int secret = 256;
static int *p = &secret;
static int other;
int main(void) {
  if (p != &secret)
    return 0;
  int out = 0;
  while (__VERIFIER_nondet_int()) {
    int *q = get();
    if (out && secret == 256 && q) {
      *q = 1;
      if (secret != 256)
        reach_error();
    }
    opaque(out ? &other : p);
    out = 1;
  }
  return 0;
}

#ifdef NATIVE // what the outside code may do
static int *kept;
int __VERIFIER_nondet_int(void) { return 1; }
int opaque(int *s) {
  if (!kept)
    kept = s;
  return 0;
}
int *get(void) { return kept; }
#endif
