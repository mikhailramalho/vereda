// RUN: -m32 --property termination --max-k-step 1
// EXPECT: ^TRUE$
// The array is larger than half the address space, but the fourth offset this
// loop would read lies past its end.
char a[3000000000u];
int main(void) {
  char *p = a;
  a[2147483648u] = 1;
  while (*p == 0)
    p += 1073741824u;
  return 0;
}
