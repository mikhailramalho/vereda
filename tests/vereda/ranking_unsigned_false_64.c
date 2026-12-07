// RUN: -m64 --property termination --max-k-step 2
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT-NOT: VERIFICATION SUCCESSFUL
int main(void) {
  unsigned long x = 0;
  while (x < ~0UL) x += 2;
  return 0;
}
