// RUN: --property unreach-call --k-induction --no-scalar-reachability
// EXPECT: ^VERIFICATION UNKNOWN
#include <stdio.h>

static struct row {
  int tag;
  const char *fmt;
} rows[] = {{1, "%d"}, {1, 0}, {0, 0}};

int main(void) {
  char buf[16];
  for (struct row *r = rows; r->tag; ++r) {
    sprintf(buf, r->fmt, 7);
  }
}
