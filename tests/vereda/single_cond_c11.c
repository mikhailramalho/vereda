// RUN: -m32 --property unreach-call
// RUN: -m64 --property unreach-call
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <threads.h>
extern void reach_error(void);
static cnd_t cv;
int main(void) {
  if (cnd_init(&cv) != thrd_success) return 0;
  if (cnd_signal(&cv) != thrd_success || cnd_broadcast(&cv) != thrd_success)
    reach_error();
  cnd_destroy(&cv);
}
