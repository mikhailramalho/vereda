// RUN: -m32 --property unreach-call
// RUN: -m64 --property unreach-call
// EXPECT: ^VERIFICATION UNKNOWN: unsupported .init_array storage$
// Padding can leave a non-callable slot in the runtime table.
static void init(void) {}
__attribute__((used, section(".init_array"), aligned(16))) static void (*p)(void) = init;
int main(void) { return 0; }
