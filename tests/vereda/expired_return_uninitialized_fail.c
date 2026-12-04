// RUN: -m64 --property valid-memsafety
// RUN: -m32 --property valid-memsafety
// RUN: -m64 --property valid-memsafety -DINITIALIZE
// RUN: -m32 --property valid-memsafety -DINITIALIZE
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: dereference failure: accessed expired variable pointer `x'

__attribute__((noinline)) static unsigned char *expired(void) {
#ifdef INITIALIZE
  unsigned char x = 0;
#else
  unsigned char x;
#endif
  return &x;
}
int main(void) { return *(volatile unsigned char *)expired(); }
