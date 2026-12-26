// RUN: --property unreach-call --incremental-bmc
// EXPECT: ^VERIFICATION FAILED$
// A function that only reads memory gives the address back as a number, which is then
// passed on.
void reach_error(void);
__attribute__((const)) unsigned long number(int *);
int opaque(unsigned long);
int *get(void);
static int secret = 256;
static int *p = &secret;
int main(void) {
  if (p != &secret)
    return 0;
  opaque(number(p));
  int *q = get();
  if (q)
    *q = 1;
  if (secret != 256)
    reach_error();
  return 0;
}

#ifdef NATIVE // what the outside code may do
static int *kept;
unsigned long number(int *s) { return (unsigned long)s; }
int opaque(unsigned long a) {
  kept = (int *)a;
  return 0;
}
int *get(void) { return kept; }
#endif
