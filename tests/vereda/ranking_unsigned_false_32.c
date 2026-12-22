// RUN: -m32 --max-k-step 2 --termination --prune-const-writes
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FAILED CHECK: non-termination$
// x stays even, never reaches the odd ~0UL, and wraps back to 0.
// EXPECT-NOT: VERIFICATION SUCCESSFUL
int main(void) {
  unsigned long x = 0;
  while (x < ~0UL) x += 2;
  return 0;
}
