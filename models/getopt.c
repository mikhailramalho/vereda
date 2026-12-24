// Models of getopt, getopt_long and getopt_long_only (#1514), checked
// against glibc's posix/getopt.c. They do not parse argv: each call gives
// any result, optind, optarg and optopt within the ranges glibc's code can
// give, with no loop, so that a main whose argc has no bound stays cheap.
// Without a model a call left the extern optind any int, and `argc - optind`
// overflowed in coreutils' comm.
#include <getopt.h>
#include <errno.h>
#include <limits.h>
#include <stddef.h>

int __VERIFIER_nondet_int(void);
unsigned long __VERIFIER_nondet_ulong(void);
void __VERIFIER_assume(int);
size_t __vereda_object_size(const void *p);
// A short option's has_arg, optional_argument for unknown text,
// or 3 if the option is absent.
int __vereda_getopt_rule(const char *options, int code);
enum { absent_option = 3 };

// Has no body: the walker gives argv[1..argc-1] any order where argc is a
// positive constant, and otherwise lets the call write argv's object, and
// what its pointers reach, with pointers to those objects, as it did for a
// bodyless getopt. glibc's exchange permutes argv[1..argc-1]; written out
// here, that needs a loop over argc, which a main whose argc has no bound
// never completes.
void __getopt_exchange(char *const argv[], int argc);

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
// What the last call left in optind, and the bound it gave it: while the
// program leaves optind alone, optind <= saved_limit needs no solver. The
// initial 1 is below any argc that gets as far as reading them.
static int saved_next = 1, saved_limit = 1;

static int options(int argc, char *const argv[], const char *optstring,
                   const struct option *longopts, int *longindex, int posix,
                   int long_only) {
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
  // An optind the program set past argc is still read: glibc parses, and may
  // move, the elements there. Only the range of optind is modelled then.
  int beyond = (optind != saved_next || saved_limit > argc) && optind > argc;
  // Otherwise only argv[1..argc-1] move, so a permutation needs argc > 2.
  // argv[0] is put back after the call; putting back the null argv[argc], at
  // a symbolic index, made github_9391_success six times slower.
  if ((argc > 2 || beyond) && (permute || finished)) {
    char *first = argv[0];
    __getopt_exchange(argv, beyond ? -1 : argc);
    ((char **)argv)[0] = first;
  }

  // optind 0 means 1. optind moves forward over options and back to the
  // first operand at the end, after a permutation or a "--", so any index
  // up to argc can follow. One the program set past argc moves by at most an
  // option and its argument.
  int limit = argc, next = __VERIFIER_nondet_int();
  if (beyond)
    limit = optind < INT_MAX - 2 ? optind + 2 : INT_MAX;
  __VERIFIER_assume(1 <= next && next <= limit);

  // optarg is null, an element of argv[1..argc-1] or the rest of one (the
  // text after "-o" or "--name="). An element the program left null is
  // given as an argument like any other.
  char *argument = NULL;
  int given = argc > 1 && __VERIFIER_nondet_int();
  if (given) {
    int i = __VERIFIER_nondet_int();
    __VERIFIER_assume(1 <= i && i < argc);
    unsigned long offset = __VERIFIER_nondet_ulong();
    __VERIFIER_assume(!offset | (offset < __vereda_object_size(argv[i])));
    argument = argv[i] + offset;
  }

  int result = -1, option = saved_option, rule = optional_argument;
  int entry = longopts && __VERIFIER_nondet_int();
  if (entry) {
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
      // longindex or the flag may point into the entry.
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
  }
  // getopt_long_only takes a val of -1 for "not a long option" and goes on
  // to a short one, the second character of the next element, keeping the
  // optarg it has set.
  int fallen = entry && long_only && result == -1 && __VERIFIER_nondet_int();
  if (!entry || fallen) {
    // -1, '?', ':' after a leading ':', 1 for an operand in order, an
    // option character, or the error of an unknown or ambiguous option,
    // whose optopt is a char (0 for a long one).
    result = __VERIFIER_nondet_int();
    __VERIFIER_assume(result == (char)result && (result != 0 || fallen) && (result != ':' || colon));
    // End and error codes are independent of the short option table.
    if (result != -1 && result != '?' && result != ':' && !fallen) {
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
  // argument, including the suffix of "--name=", is still an argument.
  if (beyond || fallen)
    rule = optional_argument;
  __VERIFIER_assume(((rule != required_argument) | given) & ((rule != no_argument) | !given));
  // Error messages go through fprintf, which may set errno.
  if (result == '?' || result == ':')
    errno = __VERIFIER_nondet_int();
  optind = saved_next = next;
  saved_limit = limit;
  optarg = argument;
  optopt = option;
  saved_argument = argument;
  saved_option = option;
  if (result == -1)
    finished = 1;
  return result;
}

int getopt(int argc, char *const argv[], const char *optstring) {
  return options(argc, argv, optstring, NULL, NULL, 0, 0);
}
// <unistd.h> redirects getopt here for a strict POSIX program.
int __posix_getopt(int argc, char *const argv[], const char *optstring) {
  return options(argc, argv, optstring, NULL, NULL, 1, 0);
}
int getopt_long(int argc, char *const argv[], const char *optstring,
                const struct option *longopts, int *longindex) {
  return options(argc, argv, optstring, longopts, longindex, 0, 0);
}
int getopt_long_only(int argc, char *const argv[], const char *optstring,
                     const struct option *longopts, int *longindex) {
  return options(argc, argv, optstring, longopts, longindex, 0, 1);
}
