// RUN: --property unreach-call --incremental-bmc
// EXPECT: ^VERIFICATION FAILED$
// A pointer from outside may equal an address that got out.
void reach_error(void);
int opaque(int *);
extern int *ext;
static int secret = 256;
static int *p = &secret;
int main(void) {
  if (p != &secret)
    return 0;
  opaque(p);
  if (ext == &secret)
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
