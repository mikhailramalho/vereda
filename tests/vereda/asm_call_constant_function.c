// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A constant operand that is a function reads as its name: this is a call
// to outside_copy, which the program does not define, so the asm stays one
// with unknown register outputs. Read with the operand still in it, the
// call would go where no name says and be refused (#1444).
extern void __VERIFIER_assert(int);
extern void outside_copy(void);

int main(void) {
  int a = 7, err;
  __asm__ __volatile__("call %P1" : "=a"(err) : "i"(&outside_copy));
  __VERIFIER_assert(a == 7);
  return 0;
}
