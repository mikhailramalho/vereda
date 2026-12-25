// RUN: -D CASE=0
// RUN: -D CASE=1
// RUN: -m32 -D CASE=0
// RUN: -m32 -D CASE=1
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: assertion
// A wide format stores through its arguments too.
#include <assert.h>
#include <wchar.h>
int main(void) {
  int x = 1;
  if (CASE)
    wprintf(L"ab%n", &x);
  else
    wscanf(L"%d", &x);
  assert(x == 1);
}
