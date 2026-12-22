// RUN: -m32 --max-k-step 3 --termination --prune-const-writes
// RUN: -m64 --max-k-step 3 --termination --prune-const-writes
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
