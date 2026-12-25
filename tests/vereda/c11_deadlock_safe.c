// RUN: --deadlock-check
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Two threads take the same two mutexes in the order given below.
#include <threads.h>
static mtx_t a, b;
static int one(void *arg) { mtx_lock(&a); mtx_lock(&b); mtx_unlock(&b); mtx_unlock(&a); return 0; }
static int two(void *arg) { mtx_lock(&a); mtx_lock(&b); mtx_unlock(&b); mtx_unlock(&a); return 0; }
int main(void) { thrd_t x, y; mtx_init(&a, mtx_plain); mtx_init(&b, mtx_plain);
 thrd_create(&x, one, 0); thrd_create(&y, two, 0); thrd_join(x, 0); thrd_join(y, 0); return 0; }
