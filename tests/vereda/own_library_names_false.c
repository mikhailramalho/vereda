// The false twin of own_library_names.c: every body runs, so count is 11.
// RUN: --incremental-bmc
// EXPECT: ^VERIFICATION FAILED$
#include <assert.h>
int count;
char pool[4];
int abs(int x) { count++; return 7; }
long labs(long x) { count++; return 7; }
unsigned long strlen(const char *s) { count++; return 7; }
int strcmp(const char *a, const char *b) { count++; return 7; }
void *memcpy(void *to, const void *from, unsigned long n) { count++; return pool; }
void *malloc(unsigned long n) { count++; return pool; }
void free(void *p) { count++; }
int isdigit(int c) { count++; return 7; }
int atoi(const char *s) { count++; return 7; }
void exit(int code) { count++; }
int main(void) {
  char to[2] = {0, 0};
  int (*volatile through)(int) = abs;
  assert(abs(-3) == 7 && through(-3) == 7 && labs(-3) == 7);
  assert(strlen("ab") == 7 && strcmp("a", "a") == 7);
  assert(memcpy(to, "a", 2) == pool && to[0] == 0);
  char *p = malloc(100);
  assert(p == pool);
  free(p);
  assert(isdigit('x') == 7 && atoi("3") == 7);
  exit(0);
  assert(count == 10);
  return 0;
}
