// printf's %n stores the number of characters written so far, sized by its
// length modifier, when the conversions before it have known output lengths
// (C17 7.21.6.1p8), and writes no other argument (#717).
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdio.h>
extern void __VERIFIER_assert(int);
extern int __VERIFIER_nondet_int(void);

int main(void) {
  int x = 0, y = 7;
  printf("ab%n %p", &x, (void *)&y);
  __VERIFIER_assert(x == 2 && y == 7);
  fprintf(stdout, "abc%n", &x);
  __VERIFIER_assert(x == 3);
  char c = __VERIFIER_nondet_int();
  short h[2] = {7, 7};
  printf("%c%%%3c%hn", c, c, &h[0]);
  __VERIFIER_assert(h[0] == 5 && h[1] == 7);
  long long l = -1;
  signed char b[2] = {7, 7};
  printf("x%lln%hhn", &l, &b[0]);
  __VERIFIER_assert(l == 1 && b[0] == 1 && b[1] == 7);
  return 0;
}
