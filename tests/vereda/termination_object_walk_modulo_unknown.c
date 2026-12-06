// RUN: -m32 --property-file %S/properties/termination.prp --unwind 3
// RUN: -m64 --property-file %S/properties/termination.prp --unwind 3
// EXPECT-NOT: ^TRUE$
// The index wraps inside the array, so the loop runs for ever without an
// out-of-bounds access.
int main(void) {
  char a[4];
  for (unsigned i = 0;; i++)
    a[i % 4] = i;
  return a[0];
}
