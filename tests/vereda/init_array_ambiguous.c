// RUN: -m32 --property unreach-call
// RUN: -m64 --property unreach-call
// EXPECT: ^VERIFICATION UNKNOWN: ambiguous .init_array order$
extern void reach_error(void);
static int state;
__attribute__((constructor)) static void a(void) { state = 1; }
static void b(void) { state = 2; }
__attribute__((used, section(".init_array"))) static void (*p)(void) = b;
int main(void) { if (state != 2) reach_error(); }
