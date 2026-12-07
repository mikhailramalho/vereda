// RUN: -m32 --property termination --unwind 1
// RUN: -m64 --property termination --unwind 1
// EXPECT: ^TRUE$
// EXPECT-NOT: ^UNKNOWN$
unsigned drain(unsigned *p) {
  unsigned *steps = __builtin_alloca(sizeof(unsigned));
  *steps = 0;
  while (*p > 0) {
    --*p;
    ++*steps;
  }
  return *steps;
}
int main(void) {
  unsigned a[2] = {7, 100};
  unsigned n = drain(&a[1]);
  while (n > 0)
    --n;
  return 0;
}
