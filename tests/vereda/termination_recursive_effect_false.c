// RUN: -m32 --unwind 1 --termination --prune-const-writes
// RUN: -m64 --unwind 1 --termination --prune-const-writes
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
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
