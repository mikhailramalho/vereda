// An ordinary bodyless call may retain a pointer for another call to return.
// RUN: -m32 --ub-pointer-check=false
// RUN: -m64 --ub-pointer-check=false
// EXPECT: ^VERIFICATION FAILED$
extern void retain(void *) __attribute__((nonnull(1)));
extern char *external_pointer(void);
extern void __VERIFIER_assert(int);
int main(void) {
  char bytes[8] = {42};
  retain(bytes);
  bytes[0] = 42;
  char *p = external_pointer();
  if (p)
    *p = 0;
  __VERIFIER_assert(bytes[0] == 42);
}
