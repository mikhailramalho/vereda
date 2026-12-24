// RUN: -m32 --property unreach-call
// RUN: -m64 --property unreach-call
// EXPECT: ^VERIFICATION UNKNOWN: observable .init_array storage$
extern void reach_error(void);
static void init(void) {}
__attribute__((used, section(".init_array"))) static void (*p)(void) = init;
__attribute__((constructor(101))) static void replace(void) { p = reach_error; }
int main(void) { return 0; }
