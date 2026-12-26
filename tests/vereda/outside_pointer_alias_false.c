// RUN: --property unreach-call --incremental-bmc
// EXPECT: ^VERIFICATION FAILED$
// A public alias of a private pointer to it.
void reach_error(void);
int *get(void);
static int secret = 256;
static int *p = &secret;
static int other;
static int *hidden = &secret;
extern int *shown __attribute__((alias("hidden")));
int main(void) {
  if (p != &secret)
    return 0;
  int *q = get();
  if (q)
    *q = 1;
  if (secret != 256)
    reach_error();
  return 0;
}

#ifdef NATIVE // what the outside code may do
int *get(void) { return shown; }
#endif
