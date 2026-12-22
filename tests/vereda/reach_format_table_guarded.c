// RUN: -m32 --k-induction --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// RUN: -m64 --k-induction --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// EXPECT: No reachable error calls
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdio.h>

static struct row {
  int tag;
  const char *fmt;
} rows[] = {{1, "%d"}, {2, "%Q"}, {1, "%x"}, {0, 0}};

static struct {
  struct row *first;
  int count;
} config = {rows, 0};

int main(void) {
  char buf[16];
  for (struct row *r = config.first; r->tag; ++r) {
    ++config.count;
    if (r->tag != 2)
      sprintf(buf, r->fmt, 7);
  }
}
