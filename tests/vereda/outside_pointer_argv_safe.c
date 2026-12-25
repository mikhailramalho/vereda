// RUN: --property unreach-call --incremental-bmc
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Nor may an argument that a bodyless function got the chance to change.
void reach_error(void);
int opaque(char *);
static int secret = 256;
static int *p = &secret;
int main(int argc, char **argv) {
  if (p != &secret)
    return 0;
  if (argc < 1)
    return 0;
  opaque((char *)argv);
  if (argv[0])
    opaque(argv[0]);
  if (secret != 256)
    reach_error();
  return 0;
}

#ifdef NATIVE // what the outside code may do
int opaque(char *s) { return 0; }
#endif
