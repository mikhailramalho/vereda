// RUN: -m32 --property termination --unwind 1
// RUN: -m64 --property termination --unwind 1
// EXPECT: ^TRUE$
// EXPECT-NOT: ^UNKNOWN$
void drain(int *a, unsigned n) {
  for (unsigned i = 0; i < n; ++i)
    while (a[i] > 0)
      --a[i];
}
int main(void) {
  int a[3] = {7, 100, -2};
  drain(a, 3);
  return 0;
}
