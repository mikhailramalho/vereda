// The program's own abs counts, so the loop ends after three calls.
// RUN: --property=termination --incremental-bmc --k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
int c;
int abs(int x) {
  c = c + 1;
  return c;
}
int main(void) {
  while (c < 3)
    abs(1);
  return 0;
}
