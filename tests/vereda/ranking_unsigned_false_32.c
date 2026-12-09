// RUN: -m32 --property termination --max-k-step 2
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FALSE_TERMINATION$
// x stays even, never reaches the odd ~0UL, and wraps back to 0.
// EXPECT-NOT: VERIFICATION SUCCESSFUL
int main(void) {
  unsigned long x = 0;
  while (x < ~0UL) x += 2;
  return 0;
}
