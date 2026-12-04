// Check if the flag don't disable other pointer checks
int main(void) {
    int* p = (int*) malloc(sizeof(int) *10); // --assume-malloc-success
    int q;
    return p[q];
}
// Imported from ESBMC regression/esbmc/no_pointer_check_1_fail
// RUN: --ub-pointer-relation-check=false --force-malloc-success
// EXPECT: ^VERIFICATION FAILED$
