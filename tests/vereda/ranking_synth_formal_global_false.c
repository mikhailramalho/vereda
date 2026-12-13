// RUN: -m32 --property termination --max-k-step 3
// RUN: -m64 --property termination --max-k-step 3
// EXPECT: ^VERIFICATION (FAILED|UNKNOWN)
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// The formal can designate a global used directly in the loop.
static unsigned n;
void drain(unsigned *a) {
  while (*a) {
    --*a;
    n = 100;
  }
}
int main(void) {
  n = 100;
  drain(&n);
  return 0;
}
