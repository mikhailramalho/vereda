// RUN: -m32 --property termination --unwind 1
// RUN: -m64 --property termination --unwind 1
// EXPECT: ^UNKNOWN$
// EXPECT-NOT: ^TRUE$
// On little-endian targets the second byte resets the counter at 256.
// A store at a nonzero offset must still count against the enclosing cell.
int main(void) {
  unsigned *cell = __builtin_alloca(sizeof(unsigned));
  *cell = 0;
  while (*cell != 256) {
    ++*cell;
    ((unsigned char *)cell)[1] = 0;
  }
  return 0;
}
