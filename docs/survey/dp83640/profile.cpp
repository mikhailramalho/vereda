#include <bitwuzla/c/bitwuzla.h>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <initializer_list>
#include <unistd.h>
extern "C" {
int __real__ZN17CamadaBzlaCaDiCaL6Solver5solveEv(void *);
int64_t _ZNK17CamadaBzlaCaDiCaL6Solver19get_statistic_valueEPKc(void *,
                                                                const char *);
BitwuzlaResult __real_bitwuzla_check_sat_assuming(Bitwuzla *, uint32_t,
                                                  BitwuzlaTerm *);
BitwuzlaResult __real_bitwuzla_check_sat(Bitwuzla *);
static int32_t (*saved)(void *);
static void *state;
void __real_bitwuzla_set_termination_callback(Bitwuzla *, int32_t (*)(void *),
                                              void *);
void __wrap_bitwuzla_set_termination_callback(Bitwuzla *b, int32_t (*f)(void *),
                                              void *s) {
  saved = f;
  state = s;
  __real_bitwuzla_set_termination_callback(b, f, s);
}
static Bitwuzla *ctx;
static void *sat;
static unsigned calls, satcalls;
static double tsat, inside, last, begin, deadline;
static double now() {
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return t.tv_sec + t.tv_nsec * 1e-9;
}
static void snapshot() {
  fprintf(stderr, "PROFILE calls=%u satcalls=%u elapsed=%.3f SAT=%.3f\n", calls,
          satcalls, now() - begin, tsat + (inside ? now() - inside : 0));
  if (sat)
    for (auto k :
         {"conflicts", "decisions", "propagations", "clauses", "ticks"})
      fprintf(
          stderr, "CADICAL %s %lld\n", k,
          (long long)_ZNK17CamadaBzlaCaDiCaL6Solver19get_statistic_valueEPKc(
              sat, k));
  const char **k, **v;
  size_t n;
  bitwuzla_get_statistics(ctx, &k, &v, &n);
  for (size_t i = 0; i < n; ++i)
    fprintf(stderr, "BZ %s %s\n", k[i], v[i]);
  fflush(stderr);
}
static int32_t poll(void *) {
  double t = now();
  if (t - last > 5 || t > deadline) {
    last = t;
    snapshot();
    if (t > deadline)
      _Exit(0);
  }
  return saved ? saved(state) : 0;
}
int __wrap__ZN17CamadaBzlaCaDiCaL6Solver5solveEv(void *s) {
  if (!satcalls && calls)
    fprintf(stderr, "PROFILE same_sat=%d\n", sat == s);
  sat = s;
  ++satcalls;
  inside = now();
  int r = __real__ZN17CamadaBzlaCaDiCaL6Solver5solveEv(s);
  tsat += now() - inside;
  inside = 0;
  return r;
}
// The cpp walk already used the solver. Preserve its counters at entry.
static void start(Bitwuzla *b, unsigned n) {
  deadline = atof(getenv("START")) + 57;
  satcalls = 0;
  tsat = 0;
  ctx = b;
  ++calls;
  begin = last = now();
  fprintf(stderr, "PROFILE start %u assumptions %u callback %p\n", calls, n,
          bitwuzla_get_termination_callback_state(b));
  if (state != bitwuzla_get_termination_callback_state(b))
    abort();
  snapshot();
  __real_bitwuzla_set_termination_callback(b, poll, b);
}
BitwuzlaResult __wrap_bitwuzla_check_sat_assuming(Bitwuzla *b, uint32_t n,
                                                  BitwuzlaTerm *a) {
  fprintf(stderr, "preflight n=%u\n", n);
  ctx = b;
  begin = now();
  auto r = __real_bitwuzla_check_sat_assuming(b, n, a);
  snapshot();
  return r;
}
BitwuzlaResult __wrap_bitwuzla_check_sat(Bitwuzla *b) {
  if (getenv("DP_DUMP")) {
    FILE *f = fopen("first.smt2", "w");
    if (!f)
      abort();
    bitwuzla_print_formula(b, "smt2", f, 2);
    fclose(f);
    _Exit(0);
  }
  start(b, 0);
  return __real_bitwuzla_check_sat(b);
}
}
#include "node/node.h"
using bzla::Node;
using bzla::node::Kind;
// Observe the first conclusion operand before rewriting. Call through to
// the original ArraySolver::lemma at the alias created by the runner.
extern "C" void orig_lemma(void *, const Node &, int);
extern "C" void _ZN4bzla5array11ArraySolver5lemmaERKNS_4NodeENS0_7LemmaIdE(
    void *p, const Node &n, int k) {
  const Node &c = n.kind() == Kind::IMPLIES ? n[1] : n;
  if (c.kind() == Kind::EQUAL) {
    const Node &s = c[0];
    if (s.kind() == Kind::SELECT) {
      auto *a = &s[0];
      int depth = 0;
      while (a->kind() == Kind::STORE) {
        depth++;
        a = &(*a)[0];
      }
      auto sym = a->symbol();
      fprintf(stderr,
              "HIST phase=%u kind=%d index=%zu root=%s prefix=%d select=%zu\n",
              calls, k, (size_t)s[1].type().bv_size(),
              sym                              ? sym->get().c_str()
              : a->kind() == Kind::CONST_ARRAY ? "const"
              : a->kind() == Kind::ITE         ? "ite"
                                               : "other",
              depth, (size_t)s.id());
    } else
      fprintf(stderr, "HIST phase=%u kind=%d other\n", calls, k);
  }
  orig_lemma(p, n, k);
}
