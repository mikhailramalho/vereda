// EXPECT: ^VERIFICATION FAILED$
// EXPECT: \[main\.null-pointer-dereference\.\d+\]  line 4  null pointer passed as argument
#include <stdio.h>
int main(void) { return fclose(NULL); }
