// RUN: -m32 --property termination --unwind 1
// RUN: -m64 --property termination --unwind 1
// EXPECT: ^FALSE_TERMINATION$
// EXPECT-NOT: ^TRUE$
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
