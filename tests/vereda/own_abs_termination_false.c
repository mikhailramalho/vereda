// The program's own abs never lets c reach 3.
// RUN: --property=termination --incremental-bmc --k-induction
// The search for a repeated state declines a function with a library name,
// so the answer is UNKNOWN for now.
// EXPECT-NOT: VERIFICATION SUCCESSFUL
int c;
int abs(int x) {
  c = 0;
  return c;
}
int main(void) {
  while (c < 3)
    abs(1);
  return 0;
}
