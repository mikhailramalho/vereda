// Unreplayed scalar events survive trace lifecycle without inventing states.
#undef NDEBUG
#include "solver/solver.h"
#include "witness/counterexample.h"
#include "witness/witness.h"
#include <llvm/Support/FileSystem.h>
#include <cassert>

using namespace vereda;

int main() {
  llvm::SmallString<128> path;
  int fd;
  assert(!llvm::sys::fs::createTemporaryFile("scalar-summary-trace", "c", fd, path));
  {
    llvm::raw_fd_ostream os(fd, true);
    os << "extern int __VERIFIER_nondet_int(void);\nextern void reach_error(void);\n"
          "int main(void) {\n  for (int i=0;i<2;++i) {\n"
          "    int x=__VERIFIER_nondet_int();\n"
          "    if (i==1 && x==11) reach_error();\n  }\n  return 0;\n}\n";
  }
  auto created = solver::create(camada::SolverKind::Bitwuzla, true);
  assert(created);
  auto &s = **created;
  encode::Terms t(s);
  auto index = t.symbol("index", s.mkBVSort(32));
  assert(s.checkSatAssuming({t.solverTerm(t.eq(index, t.bv(1, 32)))}) ==
         camada::CheckResult::SAT);
  solver::Model model(s, t);
  ir::SourceLoc start{path.str().str(), 3, 1, "main"};
  ir::SourceLoc summary{path.str().str(), 4, 3, "main"};
  ir::SourceLoc call{path.str().str(), 5, 11, "main"};
  ir::SourceLoc target{path.str().str(), 6, 25, "main"};
  checks::Checks checks{{checks::Property::Assertion, target, "reach_error", "", 1,
                         t.boolean(true)}};
  witness::WitnessModuleInfo info;
  info.inputFiles.push_back({path.str().str(), path.str().str()});
  info.nondetReturns["__VERIFIER_nondet_int"] =
      {witness::WitnessModuleInfo::RetKind::Integer, true, false};
  auto assignment = [&](walker::Trace &trace, const char *name, unsigned value) {
    trace.add(walker::Step::Assignment, t.boolean(true), start, name, t.bv(value, 32));
  };
  auto check = [&](walker::Trace &trace) {
    trace.add(walker::Step::Check, t.boolean(true), target, "reach_error");
  };
  auto text = [&](const walker::Trace &trace) {
    std::string out;
    llvm::raw_string_ostream os(out);
    witness::printCounterexample(model, trace, checks, 0, os, false);
    os.flush();
    return out;
  };
  auto witnessResult = [&](const walker::Trace &trace, bool supported) {
    std::string output;
    auto error = witness::violationWitness(model, trace, checks, 0, info, "main",
        [&](auto write) { llvm::raw_string_ostream os(output); write(os); });
    if (supported) {
      assert(!error);
      assert(output.find("type: \"target\"") != std::string::npos);
    } else {
      assert(error);
      assert(llvm::toString(std::move(error)).find("unreplayed scalar loop summary at") !=
             std::string::npos);
      assert(output.empty());
    }
    return output;
  };

  walker::Trace normal;
  assignment(normal, "x", 1);
  check(normal);
  assert(text(normal).find("x = 1;") != std::string::npos);
  assert(text(normal).find("ABSTRACT SUMMARY") == std::string::npos);
  witnessResult(normal, true);

  walker::Trace abstract;
  assignment(abstract, "x", 1);
  abstract.add(walker::Step::ScalarSummary, t.boolean(true), summary, "");
  // The event also covers an empty summary body and dependent suffix values.
  assignment(abstract, "x", 2);
  abstract.add(walker::Step::Assumption, t.boolean(true), start, "x == 2");
  assignment(abstract, "later", 3);
  check(abstract);
  auto out = text(abstract);
  assert(out.find("x = 1;") != std::string::npos);
  assert(out.find("ABSTRACT SUMMARY") != std::string::npos);
  assert(out.find("x = 2;") == std::string::npos);
  assert(out.find("later =") == std::string::npos);
  assert(out.find("Assumption:") == std::string::npos);
  assert(out.find("Violated property:") != std::string::npos);
  witnessResult(abstract, false);

  walker::Trace skipped;
  assignment(skipped, "x", 1);
  skipped.add(walker::Step::ScalarSummary, t.boolean(false), summary, "");
  assignment(skipped, "x", 2);
  check(skipped);
  assert(text(skipped).find("ABSTRACT SUMMARY") == std::string::npos);
  assert(text(skipped).find("x = 2;") != std::string::npos);
  witnessResult(skipped, true);

  normal.add(walker::Step::ScalarSummary, t.boolean(true), summary, "");
  assert(text(normal).find("ABSTRACT SUMMARY") == std::string::npos);
  witnessResult(normal, true); // A later marker cannot block an earlier violation.

  walker::Trace resumed;
  assignment(resumed, "x", 1);
  for (unsigned repeat = 0; repeat != 3; ++repeat) {
    resumed.add(walker::Step::ScalarSummary, t.boolean(true), summary, "");
    assignment(resumed, "discarded", 99);
    resumed.truncate(1);
  }
  assignment(resumed, "x", 2);
  check(resumed);
  assert(text(resumed).find("ABSTRACT SUMMARY") == std::string::npos);
  assert(text(resumed).find("x = 2;") != std::string::npos);
  witnessResult(resumed, true);

  // The solver's index is 1. The first overflow of INT_MAX + k*INT_MIN
  // is at k=1, and that of 0 + k is at INT_MAX. No prefix expansion.
  auto certified = [&](int startValue, int strideValue, unsigned k) {
    walker::Trace trace;
    auto initial = t.bv(startValue, 32), stride = t.bv(strideValue, 32);
    auto count = t.bv(INT32_MAX, 32);
    auto acc = t.add(initial, t.mul(index, stride));
    auto guard = t.eq(index, t.bv(k, 32));
    trace.add(walker::Step::ScalarSummary, t.boolean(true), summary, "");
    trace.add(walker::Step::Assignment, t.boolean(true), start, "prod", acc);
    trace.scalarReplay = walker::ScalarReplay{0, trace.size(), index, t.bv(1LL << 31, 32),
                                              initial, stride, count, acc, t.sub(count, index),
                                              true};
    trace.add(walker::Step::Check, guard, target, ""); // side exit
    return trace;
  };
  auto saved = checks[0];
  checks[0].property = checks::Property::ArithmeticOverflow;
  auto large = certified(0, 1, INT32_MAX);
  assert(text(large).find("prod = 2147483647;") != std::string::npos);
  assert(large.summaryRanges().empty());
  assert(text(certified(INT32_MAX, INT32_MIN, 1)).find("prod = -1;") != std::string::npos);
  auto fallback = [&](const walker::Trace &trace) {
    auto out = text(trace);
    assert(out.find("ABSTRACT SUMMARY") != std::string::npos);
    assert(out.find("prod =") == std::string::npos);
  };
  fallback(certified(0, 0, 1));
  fallback(certified(INT32_MAX, 1, 1)); // step guard false at k=0
  checks[0].violated = t.eq(index, t.bv(1, 32));
  fallback(large); // claim false at the threshold
  checks[0].violated = t.boolean(true);
  large.scalarReplay->inclusive = false;
  fallback(large); // inconsistent trip count
  large.scalarReplay->trips = large.scalarReplay->count;
  fallback(large); // threshold equals the exclusive bound
  fallback(certified(INT32_MIN, 1, UINT32_MAX));
  checks[0] = saved;
  large.truncate(1);
  assert(!large.scalarReplay);

  walker::Trace nondet;
  nondet.add(walker::Step::ScalarSummary, t.boolean(false), summary, "");
  size_t begin = nondet.size();
  nondet.add(walker::Step::Call, t.boolean(true), call, "__VERIFIER_nondet_int",
             t.add(index, t.bv(10, 32)));
  nondet.add(walker::Step::Check, t.eq(index, t.bv(1, 32)), target, "reach_error");
  nondet.summarise(begin, index, t.bv(2, 32), t.boolean(true));
  nondet.add(walker::Step::ScalarSummary, t.boolean(true), summary, "");
  auto replay = witnessResult(nondet, true);
  assert(replay.find("result == 10") != std::string::npos);
  assert(replay.find("result == 11") != std::string::npos);
  llvm::sys::fs::remove(path);
}
