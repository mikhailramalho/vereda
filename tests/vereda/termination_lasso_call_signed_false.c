// RUN: -m32 --unwind 4 --termination --prune-const-writes
// RUN: -m64 --unwind 4 --termination --prune-const-writes
// EXPECT: ^FAILED CHECK: non-termination$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// The callee's nsw add never overflows; the state recurs after it returns.
int level;
static void rise(void) {
  if (level < 2)
    level = level + 1;
}
int main(void) {
  while (1) {
    rise();
    level = 0;
  }
}
