// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
// An inline asm that calls a routine the program does not define stays as
// it was: its register outputs are unknown and memory is kept (#1400).
extern void __VERIFIER_assert(int);

int main(void) {
  int a = 7, err;
  unsigned long val;
  __asm__ __volatile__("call __get_user_4" : "=a"(err), "=d"(val) : "0"(&a));
  __VERIFIER_assert(a == 7);
  return 0;
}
