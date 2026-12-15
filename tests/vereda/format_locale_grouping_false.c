// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
#include <locale.h>
#include <stdio.h>
extern void reach_error(void);
#define assert(p) ((p) ? (void)0 : reach_error())
int main(void) {
  setlocale(LC_ALL, "");
  char b[32];
  int r = snprintf(b, sizeof b, "%'d", 1000000);
  assert(r == 7);
  return 0;
}
