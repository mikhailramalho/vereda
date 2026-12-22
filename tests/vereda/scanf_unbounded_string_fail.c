// A %s without a width reads as many characters as the input has, past the
// end of any destination (#1210); strcpy's loop must not hold the report back.
#include <stdio.h>
#include <string.h>

struct player {
  char name[8];
  char fortune[40];
};

int main(void) {
  int n;
  if (scanf("%d", &n) != 1 || n < 1 || n > 4)
    return 0;
  struct player players[n];
  for (int i = 0; i < n; i++) {
    scanf("%s", players[i].name);
    strcpy(players[i].fortune, "Good things come to those who wait.");
  }
  return 0;
}
// RUN: --multi-property
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED .*\[main\.array-bounds-violated\.\d+\]  line 17  dereference failure: array bounds violated by scanf length
// RUN: --multi-property --property-file %S/properties/valid-memsafety.prp
