// RUN: -m32 --property unreach-call
// RUN: -m64 --property unreach-call
// EXPECT: ^FALSE_REACH$
// FILES: reader.c
// Another file reads the slot, which has external linkage.
extern int w __attribute__((weak));
const __UINTPTR_TYPE__ slot __attribute__((used)) = (__UINTPTR_TYPE__)&w;
extern void check(void);
int main(void) { check(); }
