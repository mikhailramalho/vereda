// RUN: --property unreach-call --incremental-bmc
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The address of secret never leaves the program, so neither a pointer read from an extern
// variable nor one read again after another call may point to it.
void reach_error(void);
extern char *name;
int opaque(const char *);
static int secret = 256;
static int *p = &secret;
int main(void) {
  if (p != &secret)
    return 0;
  opaque(0);
  char *n = name;
  if (n)
    opaque(n);
  if (secret != 256)
    reach_error();
  return 0;
}

#ifdef NATIVE // what the outside code may do
static char text[4];
char *name = text;
int opaque(const char *s) {
  if (s)
    *(char *)s = 1;
  return 0;
}
#endif
