// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A constant operand that is an offset reads as its value: this is a call
// into outside_page, which the program does not define (#1444).
extern void __VERIFIER_assert(int);
extern char outside_page[];

int main(void) {
  int a = 7, err;
  __asm__ __volatile__("call outside_page+%c1" : "=a"(err) : "i"(32));
  __VERIFIER_assert(a == 7);
  return 0;
}
