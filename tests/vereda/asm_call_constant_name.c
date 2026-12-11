// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A constant operand that is part of the name an inline asm calls reads as
// its value: this is a call to __get_user_4, which the program does not
// define, so the asm stays one with unknown register outputs (#1370).
extern void __VERIFIER_assert(int);

int main(void) {
  int a = 7, err;
  unsigned long val;
  __asm__ __volatile__("call __get_user_%P3" : "=a"(err), "=d"(val) : "0"(&a), "i"(4));
  __VERIFIER_assert(a == 7);
  return 0;
}
