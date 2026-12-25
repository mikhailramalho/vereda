// RUN: --property termination --max-k-step 6
// EXPECT: ^VERIFICATION (SUCCESSFUL|UNKNOWN)
// EXPECT-NOT: FALSE_TERMINATION
// The helper hands out the address of its own local, which is dead when the
// loop writes to it: inlining the helper must not revive it.
static void get(int **out) {
  int own = 1;
  *out = &own;
}
int main(void) {
  int *p;
  get(&p);
  for (;;)
    *p = 1;
}
