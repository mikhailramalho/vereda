// EXPECT: ^VERIFICATION FAILED$
// EXPECT: null pointer passed as argument
__attribute__((nonnull(1))) int contract(void *p) { return 0; }
int main(void) { return contract(0); }
