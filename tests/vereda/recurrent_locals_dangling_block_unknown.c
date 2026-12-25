// RUN: --property termination --max-k-step 6
// EXPECT: ^VERIFICATION (SUCCESSFUL|UNKNOWN)
// EXPECT-NOT: FALSE_TERMINATION
// The pointer outlives the block of the local it points to.
int main(void) {
  int *p;
  {
    int own = 1;
    p = &own;
  }
  for (;;)
    *p = 1;
}
