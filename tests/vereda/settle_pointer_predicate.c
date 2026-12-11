// RUN: --ub-signed-overflow-check --dump-ir-only
// EXPECT: icmp eq ptr @__vereda_stdin, null
// EXPECT-NOT: call void @llvm.ubsantrap
// EXPECT-NOT: __vereda_keep_settle_pointer
// The stream model exposes stdin as a global only after the first
// InstCombine. Integer settling must preserve its pointer predicate while
// still proving the counter checks, so memory guards keep their form.
#include <stdio.h>
volatile int sink;
int main(void) {
  FILE *file = stdin;
  for (int i = 0; i < 100000; ++i) {
    if (!file)
      return 1;
    sink = i - 1;
  }
  return 0;
}
