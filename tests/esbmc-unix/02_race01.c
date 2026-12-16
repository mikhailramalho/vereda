#include <pthread.h>

int data;

void * thread_routine(void * arg)
{
  data++;
}


int main()
{
  pthread_t  t1, t2;

  pthread_create(&t1, 0, thread_routine, 0);
  pthread_create(&t2, 0, thread_routine, 0);
  
  pthread_join(t1, 0);
  pthread_join(t2, 0);

  return 0;
}
// Imported from ESBMC regression/esbmc-unix/02_race01
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Declared SC reachability dialect: races are not assertion violations.
// Both finite workers have no assertions, so every prefix is safe.
