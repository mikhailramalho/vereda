// RUN: -m64 --property valid-memsafety
// RUN: -m32 --property valid-memsafety
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: dereference failure: accessed expired variable pointer

static unsigned char *saved;
extern int __VERIFIER_nondet_int(void);
__attribute__((noinline)) static void save(int choose) {
  unsigned char a, b;
  if (choose) { saved = &a; return; }
  saved = &b;
}
int main(void) {
  save(__VERIFIER_nondet_int());
  return *(volatile unsigned char *)saved;
}
