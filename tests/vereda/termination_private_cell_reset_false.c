// RUN: -m32 --property termination --unwind 1
// RUN: -m64 --property termination --unwind 1
// EXPECT: ^FALSE_TERMINATION$
// EXPECT-NOT: ^TRUE$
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
