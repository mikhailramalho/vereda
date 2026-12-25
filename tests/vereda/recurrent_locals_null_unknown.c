// RUN: --property termination --max-k-step 6
// EXPECT: ^VERIFICATION (SUCCESSFUL|UNKNOWN)
// EXPECT-NOT: FALSE_TERMINATION
// The pointer is null on every turn, so the first write ends the run.
static void set(int *out) { *out = 1; }
int main(void) {
  int v = 1, *p = 0;
  set(&v);
  while (v)
    set(p);
  return 0;
}
