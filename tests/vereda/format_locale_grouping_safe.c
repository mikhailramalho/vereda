// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Empty integer output has no grouping separators in any numeric locale.
#include <locale.h>
#include <stdio.h>
extern void reach_error(void);
int main(void) {
  setlocale(LC_ALL, "");
  char b[32] = "old";
  int n = -1;
  int r = snprintf(b, sizeof b, "%'.0d%n", 0, &n);
  if (r != 0 || n != 0 || b[0] != 0)
    reach_error();
}
