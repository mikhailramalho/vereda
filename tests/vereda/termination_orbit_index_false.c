// RUN: -m32 --property termination --max-k-step 1
// RUN: -m64 --property termination --max-k-step 1
// EXPECT: ^(FALSE_TERMINATION|UNKNOWN)$
// EXPECT-NOT: ^TRUE$
static void scan(char *s) {
  unsigned long i = 0;
  while (s[i])
    i = (i + 2) & 3;
}
int main(void) {
  char a[4];
  a[0] = a[2] = 1;
  a[3] = 0;
  scan(a);
}
