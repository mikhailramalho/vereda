// RUN: -m32 --property termination --unwind 8
// RUN: -m64 --property termination --unwind 8
// RUN: -m32 --property termination --unwind 8 --ub-uninit-check
// RUN: -m64 --property termination --unwind 8 --ub-uninit-check
// EXPECT: ^FALSE_TERMINATION$
// EXPECT-NOT: ^TRUE$
// The step comes from a table the loop only reads, and keeps pos even forever.
unsigned table[3] = {3, 1, 2};
unsigned pos = 0;
int main(void) {
  while (pos != table[0])
    pos = (pos + table[2]) & 3;
  return 0;
}
