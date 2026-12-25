// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN
// A mutex inside a structure that no init call reaches.
#include <threads.h>
extern void reach_error(void);
static struct { int v; mtx_t m; } s; static int done;
static int w(void*a){ mtx_lock(&s.m); s.v++; mtx_unlock(&s.m); done=1; return 0; }
int main(void){ thrd_t t;
 if (thrd_create(&t,w,0) != thrd_success) return 0; thrd_join(t,0); if(!done) reach_error(); return 0; }
