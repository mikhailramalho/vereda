// RUN: --property unreach-call --incremental-bmc
// EXPECT: ^VERIFICATION FAILED$
// Let out on one path only.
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
  if (__VERIFIER_nondet_int())
    opaque(p);
  else
    opaque(&other);
  if (secret != 256)
    return 0;
  int *q = get();
  if (q)
    *q = 1;
  if (secret != 256)
    reach_error();
  return 0;
}

#ifdef NATIVE // what the outside code may do
static int *kept;
int __VERIFIER_nondet_int(void) { return 1; }
int opaque(int *s) {
  kept = s;
  return 0;
}
int *get(void) { return kept; }
#endif
