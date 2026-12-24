// RUN: -m32 --property unreach-call
// RUN: -m64 --property unreach-call
// RUN: -m32 --property unreach-call --k-induction
// RUN: -m64 --property unreach-call --k-induction
// EXPECT: ^VERIFICATION FAILED$
extern void reach_error(void);
static int s;
static void init(void) { s = 1; }
__attribute__((section(".init_array"), used)) static void (*p)(void) = init;
int main(void) { if (s) reach_error(); return 0; }
