// With <stdio.h>, clang's nonnull check already covers fclose's stream, and
// the null stream is reported once, not again for being a stream (#1505).
// RUN: --multi-property
// EXPECT: ^  FAILED       \[main\.null-pointer-dereference\.1\]  line 9  null pointer passed as argument, which is declared to never be null$
// EXPECT: ^Properties: 1 checked, 0 passed, 1 failed, 0 not checked$
#include <stdio.h>
int main(void) {
  FILE *f = fopen("file.txt", "w+");
  fclose(f);
  return 0;
}
