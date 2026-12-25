// RUN: -m32 --property termination --max-k-step 1
// EXPECT-NOT: ^TRUE$
// The array is larger than half the address space, so the two offsets this
// loop reads in turn both lie inside it.
char a[3000000000u];
int main(void) {
  char *p = a;
  while (*p == 0)
    p += 2147483648u;
  return 0;
}
