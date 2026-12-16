// Native rendezvous retain the review programs' violating prefixes.
#include <pthread.h>
#include <semaphore.h>
#include <errno.h>
#ifdef VEREDA_NATIVE
#include <stdlib.h>
static void reach_error(void) { _Exit(42); }
#else
extern void reach_error(void);
#endif
#define A(c) do { if (!(c)) reach_error(); } while (0)
