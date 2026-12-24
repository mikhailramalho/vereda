// Models of getopt, getopt_long and getopt_long_only (#1514), checked
// against glibc's posix/getopt.c. They do not parse argv: each call gives
// any result, optind, optarg and optopt within the ranges glibc's code can
// give. Only a concrete argc permits a loop over the argument vector.
// Without a model a call left the extern optind any int, and `argc - optind`
// overflowed in coreutils' comm.
#include <getopt.h>
#include <errno.h>
#include <stddef.h>

int __VERIFIER_nondet_int(void);
unsigned long __VERIFIER_nondet_ulong(void);
void __VERIFIER_assume(int);
size_t __vereda_object_size(const void *p);
int __vereda_getopt_bounded(int argc);
// A short option's has_arg, optional_argument for unknown text,
// or 3 if the option is absent.
int __vereda_getopt_rule(const char *options, int code);
enum { absent_option = 3 };

// Has no body: the walker lets a call write argv's object, and what its
// pointers reach, with pointers to those objects, as it did for a bodyless
// getopt. glibc's exchange permutes argv[1..argc-1]; a permutation written
// out needs a loop over argc, which a main whose argc has no bound never
// completes.
void __getopt_exchange(char *const argv[]);

// glibc's initial values for the globals programs declare extern. Weak, so
// that a program defining them itself keeps its definitions.
int optind __attribute__((weak)) = 1;
int opterr __attribute__((weak)) = 1;
int optopt __attribute__((weak)) = '?';
char *optarg __attribute__((weak));

// glibc's parser keeps its own optarg and optopt, starting at 0, and copies
// them out on every call: optopt changes only on an error, and for argc < 1
// both are the last call's.
static char *saved_argument;
static int saved_option;
// glibc's exchange runs under PERMUTE (no leading '+' or '-', not
// __posix_getopt; POSIXLY_CORRECT is not read, which only allows more), and
// under the other orderings at a "--" once an earlier -1 since the parser
// was initialised has left its range of skipped operands open.
static int initialized, permute, finished;

static int options(int argc, char *const argv[], const char *optstring,
                   const struct option *longopts, int *longindex, int posix) {
  if (argc < 1) {
    optarg = saved_argument;
    optopt = saved_option;
    return -1;
  }
  // Every call reads optstring's ordering flag and its leading ':'. The
  // parser initialises on its first call and when optind is 0.
  int order = optstring[0];
  if (!initialized || !optind) {
    initialized = 1;
    permute = order != '-' && order != '+' && !posix;
    finished = 0;
  }
  if (order == '-' || order == '+')
    ++optstring;
  int colon = optstring[0] == ':';
  // Only argv[1..argc-1] move, so a permutation needs argc > 2. argv[0] is
  // put back after the bodyless call; putting back the null argv[argc], at
  // a symbolic index, made github_9391_success six times slower.
  if (argc > 2 && (permute || finished)) {
    char **args = (char **)argv;
    if (__vereda_getopt_bounded(argc)) {
      // A Beneš permutation network over argv[1..argc-1]. At stride
      // one, switch adjacent pairs to route one member to each parity.
      // The inner stages permute each parity independently, then a
      // second set of switches restores the chosen output order. For an
      // odd length the unpaired input and output both use even parity.
      // All slot addresses stay concrete, preserving pointer provenance.
      unsigned n = argc - 1, top = 1;
      while (top * 2 < n)
        top *= 2;
      unsigned step = 1;
      int down = 0;
      while (step) {
        for (unsigned i = 0; i + step < n; ++i) {
          if (!(i & step) && __VERIFIER_nondet_int()) {
            char *tmp = args[1 + i];
            args[1 + i] = args[1 + i + step];
            args[1 + i + step] = tmp;
          }
        }
        if (step == top)
          down = 1;
        step = down ? step / 2 : step * 2;
      }
    } else {
      char *first = args[0];
      __getopt_exchange(argv);
      args[0] = first;
    }
  }

  // optind 0 means 1. optind moves forward over options and back to the
  // first operand at the end, after a permutation or a "--", so any index
  // up to argc can follow; one the program set past argc may stay there.
  int old = optind ? optind : 1, next = __VERIFIER_nondet_int();
  __VERIFIER_assume(1 <= next && next <= (old > argc ? old : argc));

  // optarg is null, an element of argv[1..argc-1] or the rest of one (the
  // text after "-o" or "--name=").
  char *argument = NULL;
  if (argc > 1 && __VERIFIER_nondet_int()) {
    int i = __VERIFIER_nondet_int();
    __VERIFIER_assume(1 <= i && i < argc);
    unsigned long offset = __VERIFIER_nondet_ulong();
    __VERIFIER_assume(offset < __vereda_object_size(argv[i]));
    argument = argv[i] + offset;
  }

  int result, option = saved_option, rule = optional_argument;
  if (longopts && __VERIFIER_nondet_int()) {
    // An entry with a name: its val, or 0 after storing val through its
    // flag; on an argument error '?' or ':' with optopt its val.
    unsigned long i = __VERIFIER_nondet_ulong();
    __VERIFIER_assume(i < __vereda_object_size(longopts) / sizeof *longopts);
    const struct option *e = longopts + i;
    __VERIFIER_assume(e->name != NULL);
    if (__VERIFIER_nondet_int()) {
      option = e->val;
      result = colon && __VERIFIER_nondet_int() ? ':' : '?';
    } else {
      // Read the pointer before querying another field at the symbolic
      // index. Capture has_arg before either output can overwrite it.
      int *flag = e->flag;
      rule = e->has_arg;
      if (longindex)
        *longindex = (int)i;
      if (flag) {
        *flag = e->val;
        result = 0;
      } else
        result = e->val;
    }
  } else {
    // -1, '?', ':' after a leading ':', 1 for an operand in order, an
    // option character, or the error of an unknown or ambiguous option,
    // whose optopt is a char (0 for a long one).
    result = __VERIFIER_nondet_int();
    __VERIFIER_assume(result == (char)result && result != 0 && (result != ':' || colon));
    // End and error codes are independent of the short option table.
    if (result != -1 && result != '?' && result != ':') {
      rule = __vereda_getopt_rule(optstring, result);
      // An in-order operand returns 1 with the operand as optarg.
      // A literal option byte 1 can also return 1 under its own rule.
      if (result == 1)
        rule = rule == absent_option || rule == required_argument ? required_argument : optional_argument;
      else
        __VERIFIER_assume(rule != absent_option);
    }
    if (__VERIFIER_nondet_int()) {
      option = __VERIFIER_nondet_int();
      __VERIFIER_assume(option == (char)option);
    }
  }
  // Unknown and optional rules allow both possibilities. An empty
  // argument, including the suffix of "--name=", is still non-null.
  __VERIFIER_assume(((rule != required_argument) | (argument != NULL)) &
                    ((rule != no_argument) | (argument == NULL)));
  // Error messages go through fprintf, which may set errno.
  if (result == '?' || result == ':')
    errno = __VERIFIER_nondet_int();
  optind = next;
  optarg = argument;
  optopt = option;
  saved_argument = argument;
  saved_option = option;
  if (result == -1)
    finished = 1;
  return result;
}

int getopt(int argc, char *const argv[], const char *optstring) {
  return options(argc, argv, optstring, NULL, NULL, 0);
}
// <unistd.h> redirects getopt here for a strict POSIX program.
int __posix_getopt(int argc, char *const argv[], const char *optstring) {
  return options(argc, argv, optstring, NULL, NULL, 1);
}
int getopt_long(int argc, char *const argv[], const char *optstring,
                const struct option *longopts, int *longindex) {
  return options(argc, argv, optstring, longopts, longindex, 0);
}
int getopt_long_only(int argc, char *const argv[], const char *optstring,
                     const struct option *longopts, int *longindex) {
  return options(argc, argv, optstring, longopts, longindex, 0);
}
