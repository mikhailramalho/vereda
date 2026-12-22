// RUN: -m32 --max-k-step 3 --termination --prune-const-writes
// RUN: -m64 --max-k-step 3 --termination --prune-const-writes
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
