// EXPECT: ^VERIFICATION UNKNOWN
#define INDEX 3
#include "thread_output_bytes.h"

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, writer, 0);
  stdout = stderr;
  printf("%s\n", data);
  pthread_join(t, 0);
  return 0;
}
