// RUN: -m32 --property-file %S/properties/termination.prp --unwind 1
// RUN: -m64 --property-file %S/properties/termination.prp --unwind 1
// EXPECT: ^UNKNOWN$
// EXPECT-NOT: ^TRUE$
// An allocation-size annotation is not an upper bound on the accessed object.
static volatile char first[256], second[256];
static volatile int choose;
__attribute__((alloc_size(1), noinline))
static volatile char *region(unsigned size) {
  (void)size;
  return choose ? first : second;
}
int main(void) {
  volatile char *p = region(1);
  unsigned char i = 0;
  for (;;) {
    p[i] = 1;
    ++i;
  }
}
