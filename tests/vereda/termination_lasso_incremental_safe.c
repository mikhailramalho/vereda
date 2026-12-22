// RUN: --incremental-bmc --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: ^FAILED CHECK: non-termination$
int main(void) {
  unsigned x = 1;
  while (x) {
    if (x == 1) x = 3;
    else if (x == 3) x = 2;
    else x = 0;
  }
  return 0;
}
