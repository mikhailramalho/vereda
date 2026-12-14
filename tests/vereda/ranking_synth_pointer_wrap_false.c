// RUN: -m32 --property termination --max-k-step 3
// RUN: -m64 --property termination --max-k-step 3
// EXPECT: ^VERIFICATION (FAILED|UNKNOWN)
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// Every address is in the array. A byte index wraps before reaching one-past.
int main(void) {
  int a[256];
  unsigned char i = 0;
  int *p = a;
  while (p < a + 256) {
    ++i;
    p = a + i;
  }
  return 0;
}
