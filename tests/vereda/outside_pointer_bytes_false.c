// RUN: --property unreach-call --incremental-bmc
// EXPECT: ^VERIFICATION FAILED$
// Passed as an integer read from the bytes of the pointer.
void reach_error(void);
int opaque(unsigned long);
int *get(void);
static int secret = 256;
static int *p = &secret;
int main(void) {
  if (p != &secret)
    return 0;
  union {
    int *p;
    unsigned long n;
  } u;
  u.p = p;
  opaque(u.n);
  int *q = get();
  if (q)
    *q = 1;
  if (secret != 256)
    reach_error();
  return 0;
}

#ifdef NATIVE // what the outside code may do
static int *kept;
int opaque(unsigned long a) {
  kept = (int *)a;
  return 0;
}
int *get(void) { return kept; }
#endif
