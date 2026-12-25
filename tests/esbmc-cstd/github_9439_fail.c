#include <string.h>

int main(void)
{
  char name[4] = "abc";
  return memchr(name, 'z', 64) != NULL;
}
// Imported from ESBMC regression/cstd/github_9439_fail
// RUN: -m64
// EXPECT: ^VERIFICATION FAILED$
