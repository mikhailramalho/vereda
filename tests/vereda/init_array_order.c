// RUN: -m32 --property unreach-call
// RUN: -m64 --property unreach-call
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The same callback in two slots runs twice. The linker sorts numbered
// registrations before the default section regardless of declaration order.
extern void reach_error(void);
static int state;
static void last(void) { state = state * 10 + 5; }
__attribute__((used, section(".init_array"))) static void (*end)(void) = last;
__attribute__((constructor(300))) static void fourth(void) { state = state * 10 + 4; }
static void second(void) { state = state * 10 + 2; }
static void third(void) { state = state * 10 + 3; }
__attribute__((used, section(".init_array.00200"), aligned(sizeof(void *))))
static void (*table[])(void) = {second, second, third};
__attribute__((constructor(101))) static void first(void) { state = 1; }
int main(void) {
  if (state != 122345)
    reach_error();
  return 0;
}
