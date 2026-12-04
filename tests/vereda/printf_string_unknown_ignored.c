// Disabled pointer checks do not require a bound for an unknown wide suffix.
// RUN: --ub-pointer-check=false
// RUN: --property unreach-call
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdio.h>
#include <wchar.h>
extern wchar_t *unknown_string(void);
int main(void) {
  int n = 7;
  printf("%ls%n", unknown_string(), &n);
}
