// Unreplayed scalar events survive trace lifecycle without inventing states.
#undef NDEBUG
#include "solver/solver.h"
#include "witness/counterexample.h"
#include "witness/replay.h"
#include "witness/witness.h"
#include <llvm/Support/FileSystem.h>
#include <cassert>

using namespace vereda;

// A resumed checkpoint can replace both a step and a summary with the
// same number of entries. The new offset or lower bound can expose a base.
static void replacementLayout(bool inSummary) {
  auto created = solver::create(camada::SolverKind::Bitwuzla, true);
  assert(created);
  auto &s = **created;
  encode::Terms t(s);
  t.delayLayout();
  auto base = t.symbol("base", s.mkBVSort(32));
  t.layoutBase(base);
  auto zero = t.bv(0, 32);
  auto guard = t.boolean(true);
  walker::Trace trace;
  auto append = [&](encode::Term offset, encode::Term lower) {
    auto begin = trace.size();
    trace.add(walker::Step::Assignment, guard, ir::SourceLoc{}, "x", zero, false, 0,
              nullptr, offset);
    trace.summarise(begin, zero, t.bv(4, 32), guard, lower);
  };
  append(zero, zero);
  append(zero, zero);
  trace.observeLayout(t);
  assert(t.delayingLayout());
  trace.truncate(1);
  append(inSummary ? zero : base, inSummary ? base : zero);
  trace.observeLayout(t);
  assert(!t.delayingLayout());
}

int main() {
  replacementLayout(false);
  replacementLayout(true);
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
  auto text = [&](const walker::Trace &trace, unsigned id = 0) {
    std::string out;
    llvm::raw_string_ostream os(out);
    witness::printCounterexample(model, trace, checks, id, os, false);
    os.flush();
    return out;
  };
  auto witnessResult = [&](const walker::Trace &trace, bool supported, unsigned id = 0) {
    std::string output;
    auto error = witness::violationWitness(model, trace, checks, id, info, "main",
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
  // A resumed summary begins after a concrete prefix, not at index zero.
  walker::Trace suffix;
  suffix.add(walker::Step::Call, t.boolean(true), call, "__VERIFIER_nondet_int",
             t.add(index, t.bv(10, 32)));
  suffix.summarise(0, index, t.bv(4, 32), t.boolean(true), t.bv(2, 32));
  check(suffix);
  auto tail = witnessResult(suffix, true);
  assert(tail.find("result == 10") == std::string::npos);
  assert(tail.find("result == 12") == std::string::npos);
  assert(tail.find("result == 13") == std::string::npos);

  // Structural sparsity applies to the loop's full width, including counts
  // beyond host integers. This would never finish with concrete replay.
  auto wideIndex = t.symbol("wide-index", s.mkBVSort(128));
  walker::Trace wide;
  wide.add(walker::Step::Call, t.boolean(true), call, "__VERIFIER_nondet_int", t.bv(7, 32));
  wide.summarise(0, wideIndex, t.bv(llvm::APInt(128, 1).shl(80)), t.boolean(true));
  check(wide);
  assert(text(wide).find("[ARRAY SUMMARY]") != std::string::npos);
  auto sparse = witnessResult(wide, true);
  assert(sparse.size() < 5000);
  assert(sparse.find("result == 7") == std::string::npos);

  walker::Trace empty;
  empty.add(walker::Step::Call, t.boolean(false), call, "__VERIFIER_nondet_int", t.bv(99, 32));
  empty.summarise(0, index, t.bv(0, 32), t.boolean(true));
  check(empty);
  assert(witnessResult(empty, true).find("result == 99") == std::string::npos);
  // The walk recorded thread 2 first, but its clock follows thread 1.
  // Select the same failure for the diagnostic and the witness. Equal
  // clocks retain program order and unclocked setup precedes both.
  checks.push_back({checks::Property::Assertion, target, "early failure", "", 2,
                    t.boolean(true)});
  checks.push_back({checks::Property::Unwinding, target, "cut", "", 1, t.boolean(true)});
  checks.push_back({checks::Property::MemoryLeak, target, "live", "", 1, t.boolean(false)});
  checks.push_back({checks::Property::Assertion, target, "candidate", "", 3, t.boolean(true)});
  checks.back().baseCandidate = 0;
  walker::Trace interleaved;
  assignment(interleaved, "setup", 1);
  interleaved.clock = t.bv(20, 64);
  interleaved.thread = 2;
  assignment(interleaved, "later", 2);
  interleaved.add(walker::Step::Call, t.boolean(true), call, "__VERIFIER_nondet_int", t.bv(22, 32));
  interleaved.add(walker::Step::ScalarSummary, t.boolean(true), summary, "");
  check(interleaved);
  interleaved.thread = 1;
  interleaved.clock = t.bv(10, 64);
  for (unsigned id : {2u, 3u, 4u})
    interleaved.add(walker::Step::Check, t.boolean(true), target, "skip", {}, false, id);
  interleaved.add(walker::Step::Check, t.boolean(false), target, "skip");
  assignment(interleaved, "early", 3);
  interleaved.add(walker::Step::Call, t.boolean(true), call, "__VERIFIER_nondet_int", t.bv(11, 32));
  interleaved.add(walker::Step::Check, t.boolean(true), target, "reach_error", {}, false, 1);
  check(interleaved);
  auto selected = witness::firstViolation(model, interleaved, checks, 0);
  assert(selected == 1);
  auto ordered = text(interleaved, selected);
  assert(ordered.find("setup = 1;") < ordered.find("early = 3;"));
  assert(ordered.find("early = 3;") != std::string::npos);
  assert(ordered.find("later =") == std::string::npos);
  assert(ordered.find("ABSTRACT SUMMARY") == std::string::npos);
  assert(ordered.find("thread 1\n  early failure") != std::string::npos);
  auto sequence = witnessResult(interleaved, true, selected);
  assert(sequence.find("result == 11") != std::string::npos);
  assert(sequence.find("result == 22") == std::string::npos);

  // The driver must request an exact rerun when a marker moves before
  // the target, even when the target came first in the recorded trace.
  auto barrier = [&](const walker::Trace &trace, size_t id) {
    return witness::replayTrace(model, trace, checks, id, {witness::ReplayVisitor::ScalarBarrier})
        .barrier;
  };
  assert(!barrier(interleaved, selected));
  assert(!barrier(skipped, 0));
  walker::Trace hidden;
  hidden.clock = t.bv(20, 64);
  check(hidden);
  hidden.clock = t.bv(10, 64);
  hidden.add(walker::Step::ScalarSummary, t.boolean(true), summary, "");
  assert(barrier(hidden, 0));
  witnessResult(hidden, false);
  assert(text(hidden).find("ABSTRACT SUMMARY") != std::string::npos);

  // Move a resumed summary ahead of a later use of its call site.
  // The suffix lookup follows clock order but the template indices
  // and the iteration lower bound still refer to the original trace.
  walker::Trace moved;
  moved.clock = t.bv(20, 64);
  moved.add(walker::Step::Call, t.boolean(true), call, "__VERIFIER_nondet_int", t.bv(77, 32));
  check(moved);
  moved.clock = t.bv(10, 64);
  auto from = moved.size();
  moved.add(walker::Step::Call, t.boolean(true), call, "__VERIFIER_nondet_int",
            t.add(index, t.bv(10, 32)));
  assignment(moved, "selected", 9);
  moved.summarise(from, index, t.bv(4, 32), t.boolean(true), t.bv(2, 32));
  auto inputs = witnessResult(moved, true);
  assert(inputs.find("result == 11") == std::string::npos);
  assert(inputs.find("result == 12") < inputs.find("result == 13"));
  assert(inputs.find("result == 13") < inputs.find("result == 77"));
  assert(inputs.find("result == 77") != std::string::npos);
  auto states = text(moved);
  assert(states.find("ARRAY SUMMARY") < states.find("selected = 9;"));
  assert(states.find("selected = 9;") != std::string::npos);

  llvm::sys::fs::remove(path);
}
