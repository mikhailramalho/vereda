#include <assert.h>

int main() {
    int x = 30;
    float y = 0.1;

    for(int i=0; i < x/2;i++)
        x--;

    while (x > 40)
        x-=2;

    while (y < 10)
        y+=2;

    assert(x == 40 && y > 10);

    return 0;
}
// Imported from ESBMC regression/Interval-analysis-ibex-contractor/09-loop-fail
// RUN: --ub-pointer-check=false --k-induction --unlimited-k-steps
// EXPECT: ^VERIFICATION FAILED$
