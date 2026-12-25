// RUN: --property unreach-call --incremental-bmc
// EXPECT: ^VERIFICATION FAILED$
// The program prints the address and reads one back.
void reach_error(void);
int printf(const char *, ...);
int scanf(const char *, ...);
static int secret = 256;
static int *p = &secret;
static int other;
int main(void) {
  if (p != &secret)
    return 0;
  printf("%p\n", (void *)p);
  int *q = 0;
  if (scanf("%p", (void **)&q) != 1)
    return 0;
  if (q)
    *q = 1;
  if (secret != 256)
    reach_error();
  return 0;
}
