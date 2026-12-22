// RUN: --incremental-bmc --termination --prune-const-writes
// EXPECT: ^FAILED CHECK: non-termination$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
int main(void) {
  unsigned x = 1;
  while (x) x ^= 3u;
  return 0;
}
