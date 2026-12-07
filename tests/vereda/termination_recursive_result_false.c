// RUN: -m32 --property termination --unwind 1
// RUN: -m64 --property termination --unwind 1
// EXPECT: ^UNKNOWN$
// EXPECT-NOT: ^TRUE$
static unsigned descend(unsigned n) {
  if (n != 0)
    return descend(n - 1);
  return 1;
}
int main(void) {
  while (descend(20)) {}
  return 0;
}
