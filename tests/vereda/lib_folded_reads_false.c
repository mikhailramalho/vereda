// RUN: --property valid-memsafety -D CASE=0
// RUN: --property valid-memsafety -D CASE=1
// RUN: --property valid-memsafety -D CASE=2
// RUN: --property valid-memsafety -D CASE=3
// RUN: --property valid-memsafety -D CASE=4
// RUN: --property valid-memsafety -D CASE=5
// RUN: --property valid-memsafety -D CASE=6
// RUN: --property valid-memsafety -D CASE=7
// RUN: --property valid-memsafety -D CASE=8
// RUN: --property valid-memsafety -D CASE=9
// RUN: --property valid-memsafety -D CASE=10
// RUN: --property valid-memsafety -D CASE=11
// RUN: --property valid-memsafety -D CASE=12
// RUN: -m32 --property valid-memsafety -D CASE=0
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FALSE_DEREF$
// The calls of lib_folded_reads_safe.c on an array with no zero: each reads
// past it, though the fold of the call would not.
#include <string.h>
char s[4];
int main(void) {
  s[0] = s[1] = s[2] = s[3] = 'a';
  switch (CASE) {
  case 0: return strlen(s) == 0;
  case 1: return strnlen(s, 5) == 0;
  case 2: return strchr(s, 'b') == s;
  case 3: return strchr(s, 0) == s;
  case 4: return strcmp(s, s);
  case 5: return strncmp(s, s, 5);
  case 6: return memcmp(s, s, 5);
  case 7: return memchr(s, 'b', 5) == s;
  case 8: return strstr(s, "zz") == s;
  case 9: return strcspn(s, "") == 0;
  case 10: return strpbrk(s, "b") == s;
  case 11: return strcat(s, "") != s;
  case 12: return strncat(s, "b", 0) != s;
  }
}
