// RUN: --property unreach-call --incremental-bmc
// EXPECT: ^VERIFICATION FAILED$
// Let out before main starts.
void reach_error(void);
int opaque(int *);
int *get(void);
static int secret = 256;
static int *p = &secret;
__attribute__((constructor)) static void start(void) { opaque(p); }
int main(void) {
  if (p != &secret)
    return 0;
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
int opaque(int *s) {
  kept = s;
  return 0;
}
int *get(void) { return kept; }
#endif
