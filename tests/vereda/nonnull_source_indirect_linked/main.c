// FILES: helper.c
// RUN: -m32 --multi-property
// RUN: -m64 --multi-property
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: null pointer passed as argument
// EXPECT: ^Properties: 1 checked, 0 passed, 1 failed, 0 not checked$
typedef void (*callback)(void *);
static void use(void *p) {}
extern callback target(void);
int main(void) {
  callback local = use;
  local(0);
  target()(0);
  return 0;
}
