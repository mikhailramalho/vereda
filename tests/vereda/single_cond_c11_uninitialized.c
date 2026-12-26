// RUN: -m32 --property unreach-call
// RUN: -m64 --property unreach-call
// EXPECT: ^VERIFICATION UNKNOWN
// NATIVE: UNDEFINED
// Zero storage does not initialize a C11 condition.
#include <threads.h>
static cnd_t cv;
int main(void) { cnd_signal(&cv); }
