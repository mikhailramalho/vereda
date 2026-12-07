// RUN: -m32 --property termination --unwind 1
// RUN: -m64 --property termination --unwind 1
// EXPECT: ^UNKNOWN$
// EXPECT-NOT: ^TRUE$
void drain(unsigned *p) {
  while (*p > 0)
    *p = 100;
}
int main(void) {
  unsigned a[2] = {7, 100};
  drain(&a[1]);
  return 0;
}
