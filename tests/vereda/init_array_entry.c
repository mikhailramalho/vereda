// RUN: -m32 --function=chosen --property unreach-call
// RUN: -m64 --function=chosen --property unreach-call
// EXPECT: ^VERIFICATION SUCCESSFUL$
// An explicitly chosen non-main function bypasses process startup.
extern void reach_error(void);
static int state;
static void init(void) { state = 1; }
__attribute__((used, section(".init_array"))) static void (*p)(void) = init;
int chosen(void) { if (state) reach_error(); return 0; }
int main(void) { return chosen(); }
