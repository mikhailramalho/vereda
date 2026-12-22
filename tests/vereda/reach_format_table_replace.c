// RUN: --k-induction --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// EXPECT: unmodelled buffered formatting conversion
// EXPECT: ^VERIFICATION UNKNOWN
#include <stdio.h>

static struct row {
  int tag;
  const char *fmt;
} rows[] = {{1, "%d"}, {1, "%d"}, {0, 0}};

int main(void) {
  char buf[16];
  for (struct row *r = rows; r->tag; ++r) {
    if (r == rows) rows[1].fmt = "%Q";
    sprintf(buf, r->fmt, 7);
  }
}
