// EXPECT: ^VERIFICATION FAILED$
// EXPECT: NULL pointer
// An ASCII %ls converts, so the %s reads its NULL argument.
#include <stdio.h>
#include <wchar.h>
int main(void) {
  wchar_t w[] = {0x41, 0};
  printf("%ls%s", w, (char *)0);
}
