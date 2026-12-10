// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: dereference failure: array bounds violated
// A successful non-ASCII conversion may reach the next string conversion.
#include <locale.h>
#include <stdio.h>
#include <wchar.h>
int main(void) {
  wchar_t wide[] = {0x20ac, 0};
  char unterminated[] = {'x'};
  setlocale(LC_ALL, "C.UTF-8");
  printf("%ls%s", wide, unterminated);
}
