// RUN: -m32 --property termination --max-k-step 3
// RUN: -m64 --property termination --max-k-step 3
// EXPECT: ^VERIFICATION (FAILED|UNKNOWN)
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// The write at offset zero aliases the third byte and resets the counter.
void drain(unsigned char *p) {
  unsigned *x = (unsigned *)(p - 2);
  while (*x > 1) {
    --*x;
    p[0] = 1;
  }
}
int main(void) {
  unsigned a[2] = {65538, 0};
  drain((unsigned char *)&a + 2);
  return 0;
}
