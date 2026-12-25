// RUN: -m32 --property unreach-call
// RUN: -m64 --property unreach-call
// EXPECT: ^FALSE_REACH$
// Only a constructor, which runs before main, reads the retained slot.
extern void reach_error(void);
extern int w __attribute__((weak));
static const __UINTPTR_TYPE__ slot __attribute__((used)) = (__UINTPTR_TYPE__)&w;
static int missing;
__attribute__((constructor)) static void setup(void) { missing = !slot; }
int main(void) {
  if (missing)
    reach_error();
}
