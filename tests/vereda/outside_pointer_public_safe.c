// RUN: --property unreach-call --incremental-bmc
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A function main never calls, but another file can, gives another address.
void reach_error(void);
int *get(void);
static int secret = 256;
static int *p = &secret;
static int other;
int *give(void) { return &other; }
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
int *get(void) { return give(); }
#endif
