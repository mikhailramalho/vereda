// RUN: --unwind 12
// RUN: --unwind 12 -m32
// EXPECT: ^VERIFICATION FAILED$
#include <assert.h>
#include <string.h>
#include <wchar.h>
extern size_t strlcat(char *, const char *, size_t);
int main(void) { char d[6] = "a"; assert(strlcat(d, "bc", 6) == 99); }
