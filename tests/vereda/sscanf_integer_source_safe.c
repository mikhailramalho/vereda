// RUN: -m32 --unwind 6
// RUN: -m64 --unwind 6
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdio.h>
#include <limits.h>
extern void __VERIFIER_assert(int);
int main(void) {
  int a = 99, b = 99, n = -1;
  unsigned u = 0;
  short h = 0;
  signed char c = 0;
  long l = 0;
  long long q = 0;
  int r = sscanf("  -12:0x2a 077 -1 1234", "%d:%i %o %u %2hd%n", &a, &b, &u, &u, &h, &n);
  __VERIFIER_assert(r == 5 && a == -12 && b == 42 && u == UINT_MAX && h == 12 && n == 20);
  r = sscanf("-7 123 456", "%hhd %ld %lld", &c, &l, &q);
  __VERIFIER_assert(r == 3 && c == -7 && l == 123 && q == 456);
  r = sscanf("123,x", "%*2d%d,%n%d", &a, &n, &b);
  __VERIFIER_assert(r == 1 && a == 3 && n == 4 && b == 42);
  a = 91;
  n = -1;
  r = sscanf("", "%n%d", &n, &a);
  __VERIFIER_assert(r == EOF && n == 0 && a == 91);
  r = sscanf("+", "%d", &a);
  __VERIFIER_assert(r == 0 && a == 91);
  r = sscanf("0x0!", "%i%n", &a, &n);
  __VERIFIER_assert(r == 1 && a == 0 && n == 3);
  char word[5], ch;
  r = sscanf("abc:17Q", "%3[a-z]:%d%c", word, &a, &ch);
  __VERIFIER_assert(r == 3 && word[0] == 'a' && word[2] == 'c' && word[3] == 0 && a == 17 && ch == 'Q');
  r = sscanf("  word 23", "%4s%d", word, &a);
  __VERIFIER_assert(r == 2 && word[4] == 0 && a == 23);
  r = sscanf("z-a", "%[z-a]%n", word, &n);
  __VERIFIER_assert(r == 1 && n == 3 && word[1] == '-' && word[3] == 0);
  word[1] = '!';
  r = sscanf("a", "%3c%n", word, &n);
  __VERIFIER_assert(r == 1 && n == 1 && word[0] == 'a' && word[1] == '!');
  r = sscanf("3 8", "%2$d %1$d", &a, &b);
  __VERIFIER_assert(r == 2 && a == 8 && b == 3);
  r = sscanf("1 2", "%1$d %1$d", &a);
  __VERIFIER_assert(r == 2 && a == 2);
}
