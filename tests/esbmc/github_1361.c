/* github.com/esbmc/esbmc/issues/1361: both assertions must reach the report,
   in one table, with an id each. */
#include <assert.h>

int main()
{
  for (int i = 0; i < 2; i++)
  {
    assert(2 == 3);
  }
  assert(1 == 2);
  return 0;
}
// Imported from ESBMC regression/esbmc/github_1361
// RUN: --k-induction --multi-property
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^Properties: 2 checked, \d+ passed, 2 failed, \d+ not checked$
// EXPECT: \A(?![\s\S]*VERIFICATION SUCCESSFUL)[\s\S]*\Z
