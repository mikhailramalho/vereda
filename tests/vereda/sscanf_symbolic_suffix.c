// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The end is at a different relative offset for each start position.
#include <stdio.h>
#include <assert.h>
extern unsigned __VERIFIER_nondet_uint(void);

int main(void) {
  char text[] = "ab 12";
  unsigned start = __VERIFIER_nondet_uint() & 1;
  char word[3];
  int value = 0, end = -1;
  int r = sscanf(text + start, "%s %d%n", word, &value, &end);
  assert(r == 2 && value == 12 && end == 5 - start);
  assert(word[0] == text[start] && word[1 - start] == 'b' && word[2 - start] == 0);
  return 0;
}
