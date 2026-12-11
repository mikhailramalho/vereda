// RUN: --unwind 20 -DOP=0
// RUN: --unwind 20 -DOP=1
// RUN: --unwind 20 -DOP=2
// RUN: --unwind 20 -DOP=3
// RUN: -m32 --unwind 20 -DOP=0
// RUN: -m32 --unwind 20 -DOP=1
// RUN: -m32 --unwind 20 -DOP=2
// RUN: -m32 --unwind 20 -DOP=3
// EXPECT: ^VERIFICATION SUCCESSFUL$
#define _GNU_SOURCE
#include <assert.h>
#include <locale.h>
#include <stdio.h>
#include <unistd.h>
#include <wchar.h>

// Preserve the named entry point instead of folding its string to fwrite.
__attribute__((noinline, optnone))
static int call_fputs(const char *text, FILE *stream) {
  return fputs(text, stream);
}

int main(void) {
  char bytes[16] = {0};
  FILE *s = fmemopen(bytes, sizeof bytes, "w+");
  if (!s)
    return 0;
  optind = 71;
#if OP == 0
  (void)call_fputs("xy", s);
#elif OP == 1
  (void)fputs_unlocked("xy", s);
#elif OP == 2
  (void)fseeko(s, 0, SEEK_SET);
#elif OP == 3
  (void)fseeko64(s, 0, SEEK_SET);
// OP 4 and 5 are exercised by the including lib_flush_wide_effects.c.
#elif OP == 4
  (void)fflush(s);
#else
  (void)fflush_unlocked(s);
#endif
  assert(optind == 71);
  // In the C locale, 0x100 fails conversion before %n, preserving count.
  wchar_t wide[] = {0x100, 0};
  int count = 17;
  (void)printf("%ls%n", wide, &count);
  assert(count == 17);
  fclose(s);
#ifdef END_FAIL
  assert(0);
#endif
  return 0;
}
