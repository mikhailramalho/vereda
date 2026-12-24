// RUN: -m32 --property unreach-call
// RUN: -m64 --property unreach-call
// EXPECT: ^FALSE_REACH$
extern void reach_error(void);
void fail(void) { reach_error(); }
extern void alias_fail(void) __attribute__((alias("fail")));
static void (*volatile entry)(void) = alias_fail;
int main(void) {
  if (entry == fail)
    entry();
}
