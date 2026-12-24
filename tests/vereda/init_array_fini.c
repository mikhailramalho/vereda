// RUN: -m32 --property unreach-call
// RUN: -m64 --property unreach-call
// EXPECT: ^VERIFICATION UNKNOWN: unsupported runtime section [.]fini_array$
extern void reach_error(void);
__attribute__((used, section(".fini_array"))) static void (*p)(void) = reach_error;
int main(void) { return 0; }
