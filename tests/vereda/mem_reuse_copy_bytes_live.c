// RUN: -m32 --unwind 4 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --unwind 4 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Reading pointer representations observes an address, without ptrtoint (#1677).
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
void reach_error(void) { exit(42); }
int *saved, *current;
unsigned char image[sizeof saved];
int main(void) {
  int *p = malloc(4);
  if (!p) return 0;
  saved = p;
  memcpy(image, &saved, sizeof saved);
  
  int *q = malloc(4);
  if (!q) { free(p); return 0; }
  current = q;
  if (memcmp(image, &current, sizeof current) == 0) reach_error();
  free(q);
  free(p);
  return 0;
}
