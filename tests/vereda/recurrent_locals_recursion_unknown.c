// RUN: --property termination --max-k-step 6
// EXPECT: ^VERIFICATION (SUCCESSFUL|UNKNOWN)
// EXPECT-NOT: FALSE_TERMINATION
// The helper that gets the address calls itself and ends the loop.
static void down(int *n) {
  if (*n > 3) {
    *n -= 1;
    down(n);
  } else
    *n = 0;
}
int main(void) {
  int n = 9;
  while (n)
    down(&n);
  return 0;
}
