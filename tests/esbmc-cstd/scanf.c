#include <stdio.h>
int main(int argc, char *argv[])
{
  char reg_name[12];
  printf("Enter your username:");
  scanf("%11s", reg_name); 
  printf("The program is now registered to %s.\n", reg_name);
  return 0;
}
// Imported from ESBMC regression/cstd/scanf
// RUN: --ub-signed-overflow-check --ub-shift-check --ub-float-cast-overflow-check -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Vereda: upstream safe expectation ignores scanf failure; see #837
// MODE: KNOWNBUG
// Vereda: verdict FAILED
