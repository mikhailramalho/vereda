// RUN: --property termination --max-k-step 6
// EXPECT: ^VERIFICATION (SUCCESSFUL|UNKNOWN)
// EXPECT-NOT: FALSE_TERMINATION
// The helper sets its result on the first call only; its own local is read
// unset on later ones.
static void get(int *out, int first) {
  int value;
  if (first)
    value = 1;
  *out = value;
}
int main(void) {
  int first = 1, go = 1;
  while (go) {
    get(&go, first);
    first = 0;
  }
  return 0;
}
