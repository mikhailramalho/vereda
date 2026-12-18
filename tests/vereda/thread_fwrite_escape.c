// EXPECT: unsupported: unmodelled threaded call fwrite
// EXPECT: ^VERIFICATION UNKNOWN
#include <pthread.h>
#include <stdio.h>

static void *redirect(void *arg) {
  FILE **slot = arg;
  *slot = stderr;
  return NULL;
}

int main(void) {
  pthread_t thread;
  if (pthread_create(&thread, NULL, redirect, &stdout))
    return 1;
  pthread_join(thread, NULL);
  fwrite("ok", 1, 2, stdout);
  return 0;
}
