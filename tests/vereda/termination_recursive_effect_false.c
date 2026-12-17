// RUN: -m32 --property termination --unwind 1
// RUN: -m64 --property termination --unwind 1
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: ^TRUE$
static unsigned state;
static unsigned descend(unsigned n) {
  state = 1;
  if (n != 0)
    return descend(n - 1);
  return 0;
}
int main(void) {
  descend(20);
  while (state) {}
  return 0;
}
