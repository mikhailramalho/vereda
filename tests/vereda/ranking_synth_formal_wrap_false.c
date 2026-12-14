// RUN: -m32 --property termination --max-k-step 3
// RUN: -m64 --property termination --max-k-step 3
// EXPECT: ^VERIFICATION (FAILED|UNKNOWN)
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// Modular decrement by two misses zero for odd counts.
void drain(unsigned *a) {
  while (*a)
    *a -= 2;
}
int main(void) {
  unsigned a[2] = {7, 101};
  drain(a + 1);
  return 0;
}
