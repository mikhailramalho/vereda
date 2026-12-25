// RUN: --property unreach-call --incremental-bmc
// EXPECT: ^VERIFICATION FAILED$
// Another file reads a public variable that main stores the address in.
void reach_error(void);
int opaque(void);
int *get(void);
int *pub;
static int secret = 256;
static int *p = &secret;
int main(void) {
  if (p != &secret)
    return 0;
  pub = p;
  opaque();
  int *q = get();
  if (q)
    *q = 1;
  if (secret != 256)
    reach_error();
  return 0;
}

#ifdef NATIVE // what the outside code may do
int opaque(void) { return 0; }
int *get(void) { return pub; }
#endif
