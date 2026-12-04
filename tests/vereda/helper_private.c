// A model helper may overwrite bytes without exposing its caller's object.
// RUN: -m32 --ub-pointer-check=false
// RUN: -m64 --ub-pointer-check=false
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);
extern void __vereda_havoc(void *);
extern char *external_pointer(void);
int main(void) {
  char bytes[8];
  if (__VERIFIER_nondet_int())
    __vereda_havoc(bytes);
  bytes[0] = 42;
  char *p = external_pointer();
  if (p)
    *p = 0;
  __VERIFIER_assert(bytes[0] == 42);
}
