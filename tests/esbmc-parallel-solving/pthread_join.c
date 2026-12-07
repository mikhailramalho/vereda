#include <pthread.h>

int main() 
{ 
    for (;;) 
        pthread_join(0, 0);
}
// Imported from ESBMC regression/parallel-solving/pthread_join
// RUN: --k-induction
// MODE: FUTURE
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Vereda: verdict UNKNOWN
