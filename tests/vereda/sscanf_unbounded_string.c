// sscanf's %s without a width reads no more than its source holds, so it
// fits a destination as long as the source (#1210).
#include <stdio.h>

int main(void) {
  char word[6];
  sscanf("hello", "%s", word);
  return 0;
}
// EXPECT: ^VERIFICATION SUCCESSFUL$
