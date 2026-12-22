// RUN: -m32 --max-k-step 2 --termination --prune-const-writes
// RUN: -m64 --max-k-step 2 --termination --prune-const-writes
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// EXPECT-NOT: A linear ranking bounds every continuing iteration
// C permits argc == 0. The ordinary walk assumes argc >= 1; ranking
// must not use that convention to prove termination of the false case.
int main(int argc, char **argv) {
  unsigned x = 10000;
  while (x > 0) {
    if (argc > 0) --x;
  }
  return 0;
}
