// RUN: -m32 --property termination --unwind 1
// RUN: -m64 --property termination --unwind 1
// EXPECT: ^UNKNOWN$
// EXPECT-NOT: ^TRUE$
// Unsigned arithmetic may wrap forever; promotion must preserve that fact.
int main(void) {
  unsigned *cell = __builtin_alloca(sizeof(unsigned));
  cell[0] = 0;
  while (cell[0] != 3)
    cell[0] += 2;
  return 0;
}
