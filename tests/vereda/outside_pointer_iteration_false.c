// RUN: --property unreach-call --incremental-bmc
// EXPECT: ^VERIFICATION FAILED$
// Let out in an earlier iteration of the loop.
void reach_error(void);
int opaque(int *);
int *get(void);
static int secret = 256;
static int *p = &secret;
static int other;
int main(void) {
  if (p != &secret)
    return 0;
  for (int i = 0; i < 2; i++) {
    int *q = get();
    if (i == 1 && secret == 256 && q) {
      *q = 1;
      if (secret != 256)
        reach_error();
    }
    opaque(i ? &other : p);
  }
  return 0;
}

#ifdef NATIVE // what the outside code may do
static int *kept;
int opaque(int *s) {
  kept = s;
  return 0;
}
int *get(void) { return kept; }
#endif
