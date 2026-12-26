// RUN: --property unreach-call --incremental-bmc
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Nor may a pointer a bodyless function returns.
void reach_error(void);
char *text(const char *);
int opaque(char *);
static int secret = 256;
static int *p = &secret;
int main(void) {
  if (p != &secret)
    return 0;
  char *n = text("x");
  if (n)
    opaque(n);
  if (secret != 256)
    reach_error();
  return 0;
}

#ifdef NATIVE // what the outside code may do
static char buf[4];
char *text(const char *s) { return buf; }
int opaque(char *s) { return *s = 1; }
#endif
