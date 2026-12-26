// RUN: --property unreach-call --incremental-bmc
// EXPECT: ^VERIFICATION FAILED$
// Stored in an extern variable, the address is known outside.
void reach_error(void);
int opaque(void);
int *get(void);
extern int *ext;
static int secret = 256;
static int *p = &secret;
int main(void) {
  if (p != &secret)
    return 0;
  ext = p;
  opaque();
  int *q = get();
  if (q)
    *q = 1;
  if (secret != 256)
    reach_error();
  return 0;
}

#ifdef NATIVE // what the outside code may do
int *ext;
int opaque(void) { return 0; }
int *get(void) { return ext; }
#endif
