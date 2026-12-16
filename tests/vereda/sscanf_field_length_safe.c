// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdio.h>
#include <assert.h>
extern void __VERIFIER_nondet_memory(void *, __SIZE_TYPE__);
int main(void) {
  char src[48], word[6] = "start";
  __VERIFIER_nondet_memory(src, sizeof src);
  src[0] = ' ';
  src[1] = 'a';
  src[2] = 'b';
  src[3] = ' ';
  src[47] = 0;
  int n = -1;
  int r = sscanf(src, "%s%n", word + 2, &n);
  assert(r == 1 && n == 3);
  assert(word[1] == 't' && word[2] == 'a' && word[3] == 'b' && word[4] == 0);
  r = sscanf(src, " %[^ ]%n", word + 3, &n);
  assert(r == 1 && n == 3 && word[3] == 'a' && word[4] == 'b' && word[5] == 0);
  r = sscanf(src, "%[a-z]", word);
  assert(r == 0 && word[0] == 's');
  // A symbolic match length must select the same bytes as the source.
  __VERIFIER_nondet_memory(src, sizeof src);
  src[0] = 'a';
  src[3] = ',';
  src[47] = 0;
  word[3] = 'z';
  r = sscanf(src, "%[a-z]%n", word, &n);
  assert(r == 1 && n >= 1 && n <= 3 && word[n] == 0 && word[0] == 'a');
  if (n >= 2)
    assert(word[1] == src[1]);
  if (n == 3)
    assert(word[2] == src[2]);
  else
    assert(word[3] == 'z');
  return 0;
}
