// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^TRUE$
// EOF or a matching failure leaves all destinations alone. Later assignments
// overwrite only when reached, including one to the same shared cell.
#include <pthread.h>
#include <stdio.h>
extern void reach_error(void);
static int a = 21;
static unsigned char b = 42;
static void *worker(void *arg) {
  unsigned long local = 40;
  int n = scanf("%2d %*d %1lx %1hho %1d", &a, &local, &b, &a);
  if (n < EOF || n > 4) reach_error();
  if (n <= 0 && a != 21) reach_error();
  if (n >= 1 && n < 4 && (a < -9 || a > 99)) reach_error();
  if (n == 4 && (a < 0 || a > 9)) reach_error();
  if (n < 2 ? local != 40 : local > 15) reach_error();
  if (n < 3 ? b != 42 : b > 7) reach_error();
  return 0;
}
int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
}
