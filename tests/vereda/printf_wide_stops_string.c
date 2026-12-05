// EXPECT: ^VERIFICATION SUCCESSFUL$
// A failed C-locale %ls stops printf before the %s reads its argument.
#include <stdio.h>
#include <wchar.h>
int main(void) {
  wchar_t w[] = {0x100, 0};
  printf("%ls%s", w, (char *)0);
}
