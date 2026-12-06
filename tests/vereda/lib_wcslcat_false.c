// RUN: --unwind 12
// RUN: --unwind 12 -m32
// EXPECT: ^VERIFICATION FAILED$
#include <assert.h>
#include <string.h>
#include <wchar.h>
extern size_t wcslcat(wchar_t *, const wchar_t *, size_t);
int main(void) { wchar_t d[6] = L"a"; assert(wcslcat(d, L"bc", 6) == 99); }
