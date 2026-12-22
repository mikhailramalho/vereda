// RUN: -m32 --unwind 1 --termination --prune-const-writes
// RUN: -m64 --unwind 1 --termination --prune-const-writes
// EXPECT: ^FAILED CHECK: non-termination$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// The store in the body resets the recurrence on every iteration.
int main(void) {
  int *cell = __builtin_alloca(sizeof(int));
  cell[0] = 100;
  while (cell[0] > 0) {
    --cell[0];
    cell[0] = 100;
  }
  return 0;
}
