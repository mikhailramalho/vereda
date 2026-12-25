// RUN: --property valid-memsafety
// RUN: -m32 --property valid-memsafety
// EXPECT: ^VERIFICATION SUCCESSFUL$
// InstCombine can fold each of these calls to fewer reads than it makes, or to
// none. Every string ends in its object here, so all the reads are valid.
#include <string.h>
extern unsigned __VERIFIER_nondet_uint(void);
char s[4];
int main(void) {
  s[0] = s[1] = s[2] = 'a';
  unsigned i = __VERIFIER_nondet_uint();
  switch (i % 13) {
  case 0: return strlen(s) == 0;
  case 1: return strnlen(s, 5) == 0;
  case 2: return strchr(s, 'b') == s;
  case 3: return strchr(s, 0) == s;
  case 4: return strcmp(s, s);
  case 5: return strncmp(s, s, 5);
  case 6: return memcmp(s, s, 4);
  case 7: return memchr(s, 'b', 4) == s;
  case 8: return strstr(s, "zz") == s;
  case 9: return strcspn(s, "") == 0;
  case 10: return strpbrk(s, "b") == s;
  case 11: return strcat(s, "") != s;
  case 12: return strncat(s, "b", 0) != s;
  }
}
