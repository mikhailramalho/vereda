// RUN: --property unreach-call --incremental-bmc
// EXPECT: ^VERIFICATION FAILED$
// Let out by a function that only outside code calls.
void reach_error(void);
int run(int *(*)(void));
int *get(void);
static int secret = 256;
static int *p = &secret;
static int *give(void) { return p; }
int main(void) {
  if (p != &secret)
    return 0;
  run(give);
  int *q = get();
  if (q)
    *q = 1;
  if (secret != 256)
    reach_error();
  return 0;
}

#ifdef NATIVE // what the outside code may do
static int *kept;
int run(int *(*f)(void)) {
  kept = f();
  return 0;
}
int *get(void) { return kept; }
#endif
