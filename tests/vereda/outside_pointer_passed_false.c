// RUN: --property unreach-call --incremental-bmc
// EXPECT: ^VERIFICATION FAILED$
// Passed to a bodyless function, which keeps it. The extern variable is read once before
// too: that read must not rule out what a later one finds.
void reach_error(void);
int opaque(int *);
extern int *ext;
static int secret = 256;
static int *p = &secret;
int main(void) {
  if (p != &secret)
    return 0;
  int *before = ext;
  opaque(p);
  if (secret != 256)
    return 0;
  int *q = ext;
  if (q)
    *q = before ? 2 : 1;
  if (secret != 256)
    reach_error();
  return 0;
}

#ifdef NATIVE // what the outside code may do
int *ext;
int opaque(int *s) {
  ext = s;
  return 0;
}
#endif
