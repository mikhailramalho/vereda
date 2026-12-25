// RUN: --property unreach-call --incremental-bmc
// EXPECT: ^VERIFICATION FAILED$
// The program prints the bytes of the pointer as a string and reads them back.
void reach_error(void);
int printf(const char *, ...);
int scanf(const char *, ...);
static int secret = 256;
static int *p = &secret;
int main(void) {
  if (p != &secret)
    return 0;
  printf("%s\n", (char *)&p);
  int *q = 0;
  if (scanf("%7s", (char *)&q) != 1)
    return 0;
  if (q)
    *q = 1;
  if (secret != 256)
    reach_error();
  return 0;
}
