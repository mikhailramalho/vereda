// RUN: -m32
// RUN: -m64
// EXPECT: VERIFICATION UNKNOWN
// EXPECT: unresolved sscanf field length
// An unsupported preceding conversion leaves the start of the word unknown.
#include <stdio.h>
int main(void) {
  float f;
  char word[6];
  sscanf("1.5 toolongword", "%f %s", &f, word);
  return 0;
}
