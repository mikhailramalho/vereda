// RUN: -m32 --unwind 1 --termination --prune-const-writes
// RUN: -m64 --unwind 1 --termination --prune-const-writes
// EXPECT: ^FAILED CHECK: non-termination$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// This partial write is after initialization, so it must stay in the proof.
int main(void) {
  unsigned *cell = __builtin_alloca(sizeof(unsigned));
  *cell = 1;
  while (*cell > 0) {
    --*cell;
    *(unsigned char *)cell = 1;
  }
  return 0;
}
