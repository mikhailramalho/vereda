#include <stdlib.h>

int main ( void )
{ 
   int i;
   char* p;
   free(p);

}
// Imported from ESBMC regression/cbmc/01_cbmc_Free7
// RUN: --memory-leak-check
// EXPECT: ^VERIFICATION FAILED$
