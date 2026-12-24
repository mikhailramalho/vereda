// A resumed step has the same check formula as a fresh step at that bound,
// for a loop in the entry function, a callee, and each of two sequential
// loops across either one or two functions, with and without loop-header
// candidates (analysis/candidates.h). A candidate's check fails where the
// candidate is wrong: on the entry arrival,
// or one iteration after a havoc that satisfies all of them.
#undef NDEBUG
#include "analysis/recurrences.h"
#include "encode/encoder.h"
#include "solver/solver.h"
#include "walker/walker.h"
#include <llvm/AsmParser/Parser.h>
#include <llvm/IR/Module.h>
#include <llvm/Support/SourceMgr.h>
#include <cassert>

using namespace vereda;

// A candidate on the loop header: value lies in [lo,hi); x is the phi
// and g the global.
struct Claim {
  const char *value;
  unsigned lo, hi;
  bool fails; // its check
  enum Guard { None, True, False, HeaderPhi, Global, WrongWidth, ForeignArgument } guard = None;
  bool ignored = false;
};

static void compare(bool safe, bool callee, std::vector<Claim> claims,
                    bool sequential = false, unsigned target = 0) {
  llvm::LLVMContext ctx;
  llvm::SMDiagnostic diagnostic;
  std::string ir = R"(
target datalayout = "e-p:64:64-i64:64-n8:16:32:64"
target triple = "x86_64-unknown-linux-gnu"
declare i32 @__VERIFIER_nondet_uint()
declare void @__VERIFIER_assert(i32)
@g = global i32 0
)";
  ir += callee ? "define void @count() {\n" : "define i32 @main() {\n";
  ir += R"(entry:
  br label %loop
loop:
  %x = phi i32 [0, %entry], [%next, %body]
  %choice = call i32 @__VERIFIER_nondet_uint()
  %more = icmp ne i32 %choice, 0
  br i1 %more, label %body, label %exit
body:
  %ok = icmp ne i32 %x, 3
  %assert = zext i1 %ok to i32
  call void @__VERIFIER_assert(i32 %assert)
  %zero = icmp eq i32 %x, 0
  %one = icmp eq i32 %x, 1
  %two = icmp eq i32 %x, 2
  %tail = select i1 %two, i32 3, i32 4
  %mid = select i1 %one, i32 0, i32 %tail
)";
  ir += safe ? "  %next = select i1 %zero, i32 1, i32 %mid\n"
             : "  %next = add i32 %x, 1\n";
  ir += R"(
  store i32 %x, ptr @g
  br label %loop
exit:
)";
  if (callee)
    ir += R"(  ret void
}
define i32 @main() {
entry:
  call void @count()
)";
  if (sequential)
    ir += R"(  br label %second
second:
  %j = phi i32 [0, %exit], [%inc, %secondbody]
  %again = call i32 @__VERIFIER_nondet_uint()
  %continue = icmp ne i32 %again, 0
  br i1 %continue, label %secondbody, label %secondexit
secondbody:
  %inc = add i32 %j, 1
  br label %second
secondexit:
)";
  ir += R"(  %value = load i32, ptr @g
  %exitok = icmp ne i32 %value, 3
  %exitassert = zext i1 %exitok to i32
  call void @__VERIFIER_assert(i32 %exitassert)
  ret i32 0
}
)";
  if (sequential && callee)
    ir.replace(ir.find("[0, %exit]"), 10, "[0, %entry]");
  // Keep the arrival walk alive through bound 7 in the unsafe variant too.
  if (sequential)
    ir.replace(ir.find("[0, %entry]"), 11, "[10, %entry]");
  auto module = llvm::parseAssemblyString(ir, diagnostic, ctx);
  assert(module);
  auto created = solver::create(camada::SolverKind::Bitwuzla, true);
  assert(created);
  auto solver = std::move(*created);
  encode::Terms terms(*solver);
  memory::Memory memory(terms, module->getDataLayout());
  encode::Encoder encoder(terms, memory);
  checks::Checks checks;
  walker::Trace trace;
  auto &entry = *module->getFunction("main");
  auto &loopFunction = *module->getFunction(callee ? "count" : "main");
  const llvm::BasicBlock *header = &*std::next(loopFunction.begin());
  walker::Candidates candidates;
  for (const Claim &c : claims) {
    const llvm::Value *v = *c.value == 'g' ? module->getNamedGlobal("g")
                                           : static_cast<const llvm::Value *>(&header->front());
    candidates.list.push_back({header, {{v, llvm::APInt(32, 1)}},
                               {llvm::ConstantRange(llvm::APInt(32, c.lo), llvm::APInt(32, c.hi))}});
    auto zero = llvm::ConstantInt::get(llvm::Type::getInt32Ty(ctx), 0);
    auto minusOne = llvm::ConstantInt::getSigned(llvm::Type::getInt32Ty(ctx), -1);
    auto &candidate = candidates.list.back();
    if (c.guard == Claim::True)
      candidate.ifSignedLE = std::make_pair(minusOne, zero);
    else if (c.guard == Claim::False)
      candidate.ifSignedLE = std::make_pair(zero, minusOne);
    else if (c.guard == Claim::HeaderPhi)
      candidate.ifSignedLE = std::make_pair(&header->front(), zero);
    else if (c.guard == Claim::Global)
      candidate.ifSignedLE = std::make_pair(module->getNamedGlobal("g"), zero);
    else if (c.guard == Claim::WrongWidth)
      candidate.ifSignedLE = std::make_pair(llvm::ConstantInt::getTrue(ctx), zero);
    else if (c.guard == Claim::ForeignArgument) {
      auto *other = llvm::Function::Create(
          llvm::FunctionType::get(llvm::Type::getVoidTy(ctx), {llvm::Type::getInt32Ty(ctx)}, false),
          llvm::GlobalValue::ExternalLinkage, "other", *module);
      candidate.ifSignedLE = std::make_pair(other->getArg(0), zero);
    }
  }
  walker::Options opts;
  opts.candidates = &candidates;
  opts.induction = 1;
  opts.summarise = false;
  opts.showIterations = false;
  auto headers = walker::inductionHeaders(entry);
  if (sequential) {
    assert(headers.size() == 2);
    opts.inductionHeader = headers[target];
  }
  walker::Incremental walk(entry, opts, encoder, memory, checks, trace);
  // The step learns an assumed range as a fact. A failing claim can narrow
  // to one value (an equality, or a range whose next iterate leaves it, as
  // x in [0,2) and x+1 in [0,2) give x = 0), so the havoc iteration folds to
  // constants, the next header's assumption folds to false, no path reaches
  // the last iteration and the walk keeps no checkpoint from bound 2 on. The
  // driver drops a failing candidate and starts a fresh step anyway. Any
  // other candidate keeps the walk resumable.
  bool claimFails = false;
  for (const Claim &c : claims)
    claimFails |= c.fails && !c.ignored;
  // Compare an independently resumed step with fresh walks sharing only
  // their static analyses across bounds.
  walker::ModuleCache cache;
  uint64_t expectedEpoch = 0;
  for (unsigned k : {1u, 2u, 4u, 7u}) {
    auto error = walk.advance(k);
    assert(!error);
    assert(walk.resumable() || (k > 1 && claimFails));
    memory::Memory freshMemory(terms, module->getDataLayout());
    encode::Encoder freshEncoder(terms, freshMemory);
    checks::Checks freshChecks;
    walker::Trace freshTrace;
    walker::Candidates freshCandidates{candidates.list, {}};
    walker::Options freshOpts = opts;
    freshOpts.moduleCache = &cache;
    freshOpts.induction = k;
    freshOpts.candidates = &freshCandidates;
    error = walker::walk(entry, freshOpts, freshEncoder, freshMemory, freshChecks, freshTrace);
    assert(!error);
    assert(checks.size() == freshChecks.size());
    for (size_t i = 0; i < checks.size(); ++i) {
      assert(checks[i].property == freshChecks[i].property);
      auto different = terms.lnot(terms.eq(checks[i].violated, freshChecks[i].violated));
      assert(solver->checkSatAssuming({terms.solverTerm(different)}) == camada::CheckResult::UNSAT);
    }
    assert(candidates.checks == freshCandidates.checks);
    for (size_t n = 0; n < claims.size(); ++n) {
      if (claims[n].ignored) {
        assert(candidates.checks[n] == SIZE_MAX);
        continue;
      }
      auto violated = terms.solverTerm(checks[candidates.checks[n]].violated);
      assert(solver->checkSatAssuming({violated}) ==
             (claims[n].fails ? camada::CheckResult::SAT : camada::CheckResult::UNSAT));
    }
    // No suffix constraint may silently make that equivalence vacuous.
    assert(terms.constraintsEpoch() == expectedEpoch);
    assert(solver->checkSatAssuming({}) == camada::CheckResult::SAT);
    // Even a contradiction added while querying this suffix must be gone
    // before the next advance and its comparison with a fresh walk.
    terms.addConstraint(terms.boolean(false));
    expectedEpoch += 2; // one assertion and its retraction
    assert(solver->checkSatAssuming({}) == camada::CheckResult::UNSAT);
    if (!walk.resumable())
      break;
  }
}

// Each extra range is a real entry and preservation obligation, even when
// another candidate also holds. Both are refuted by legitimate wrapping states.
static void conditionalCandidateChecks() {
  llvm::LLVMContext ctx;
  llvm::SMDiagnostic diagnostic;
  auto module = llvm::parseAssemblyString(R"IR(target datalayout = "e-p:64:64-i64:64-n8:16:32:64"
target triple = "x86_64-unknown-linux-gnu"
declare void @reach_error()
declare i8 @__VERIFIER_nondet_uchar()
declare void @__VERIFIER_assume(i32)
define i32 @main() {
entry:
 %n = call i8 @__VERIFIER_nondet_uchar()
 %large = icmp uge i8 %n, -2
 %a = zext i1 %large to i32
 call void @__VERIFIER_assume(i32 %a)
 br label %head
head:
 %i = phi i8 [ 0, %entry ], [ %inext, %head2 ]
 %j = phi i8 [ 0, %entry ], [ %jnext, %head2 ]
 %more = icmp ult i8 %i, %n
 br i1 %more, label %body, label %exit
body:
 %inext = add i8 %i, 4
 %odd = and i8 %inext, 4
 %choose = icmp ne i8 %odd, 0
 %added = add i8 %j, 3
 %jnext = select i1 %choose, i8 %added, i8 %j
 %rem = urem i8 %jnext, 3
 %bad = icmp ne i8 %rem, 0
 br i1 %bad, label %fail, label %head2
head2:
 br label %head
fail:
 call void @reach_error()
 ret i32 0
exit:
 ret i32 0
}
)IR", diagnostic, ctx);
  assert(module);
  auto created = solver::create(camada::SolverKind::Bitwuzla, true);
  assert(created);
  auto solver = std::move(*created);
  encode::Terms terms(*solver);
  memory::Memory memory(terms, module->getDataLayout());
  encode::Encoder encoder(terms, memory);
  checks::Checks checks;
  walker::Trace trace;
  auto &entry = *module->getFunction("main");
  walker::Candidates candidates;
  candidates.list = analysis::recurrenceCandidates(entry, true);
  walker::Options opts;
  opts.candidates = &candidates;
  opts.induction = 1;
  opts.summarise = false;
  opts.showIterations = false;
  auto error = walker::walk(entry, opts, encoder, memory, checks, trace);
  assert(!error);
  unsigned refuted = 0;
  llvm::ConstantRange nonnegative(llvm::APInt(8, 0), llvm::APInt::getSignedMinValue(8));
  for (size_t n = 0; n < candidates.list.size(); ++n) {
    const auto &candidate = candidates.list[n];
    if (candidate.modulus || candidate.allowed.size() != 1 ||
        candidate.allowed.front() != nonnegative)
      continue;
    assert(candidates.checks[n] != SIZE_MAX);
    assert(candidates.evidence[n].entryChecked && candidates.evidence[n].stepChecked);
    auto violated = terms.solverTerm(checks[candidates.checks[n]].violated);
    assert(solver->checkSatAssuming({violated}) == camada::CheckResult::SAT);
    ++refuted;
  }
  assert(refuted == 2);
}

// Base evidence must include intermediate headers and the exit header, and
// must roll back and replay just like ordinary claims. An unevaluable
// candidate supplies no evidence. Internal failures never become program bugs.
static void baseCandidates(bool summarized = false) {
  llvm::LLVMContext ctx;
  llvm::SMDiagnostic diagnostic;
  std::string ir = R"(
target datalayout = "e-p:64:64-i64:64-n8:16:32:64"
define i32 @main() {
entry:
  br label %loop
loop:
  %x = phi i32 [0, %entry], [%next, %body]
  %more = icmp ult i32 %x, 3
  br i1 %more, label %body, label %exit
body:
  %next = add i32 %x, 1
  br label %loop
exit:
  ret i32 0
}
)";
  if (summarized)
    ir.replace(ir.find("icmp ult i32 %x, 3"), std::string("icmp ult i32 %x, 3").size(),
               "icmp ult i32 %x, 300");
  auto module = llvm::parseAssemblyString(ir, diagnostic, ctx);
  assert(module);
  auto &entry = *module->getFunction("main");
  const auto *header = &*std::next(entry.begin());
  auto range = [](unsigned lo, unsigned hi) {
    return llvm::ConstantRange(llvm::APInt(32, lo), llvm::APInt(32, hi));
  };
  walker::Candidates candidates;
  for (auto allowed : {llvm::SmallVector<llvm::ConstantRange, 1>{range(0, 4)},
                       llvm::SmallVector<llvm::ConstantRange, 1>{range(0, 1), range(3, 4)},
                       llvm::SmallVector<llvm::ConstantRange, 1>{range(0, 3)}})
    candidates.list.push_back({header, {{&header->front(), llvm::APInt(32, 1)}}, allowed});
  candidates.list.push_back({header, {{&header->front(), llvm::APInt(16, 1)}},
                            {llvm::ConstantRange(llvm::APInt(16, 0), llvm::APInt(16, 4))}});
  auto created = solver::create(camada::SolverKind::Bitwuzla, true);
  assert(created);
  auto solver = std::move(*created);
  encode::Terms terms(*solver);
  memory::Memory memory(terms, module->getDataLayout());
  encode::Encoder encoder(terms, memory);
  checks::Checks checks;
  walker::Trace trace;
  std::set<const llvm::BasicBlock *> finished;
  walker::Options opts;
  opts.unwind = 1;
  opts.candidates = &candidates;
  opts.finishedLoops = &finished;
  opts.showIterations = false;
  // The longer variant exercises missing header evidence through a summary.
  opts.summarise = summarized;
  walker::Incremental walk(entry, opts, encoder, memory, checks, trace);
  for (unsigned k : (summarized ? std::vector<unsigned>{1} : std::vector<unsigned>{1, 2, 4})) {
    auto error = walk.advance(k);
    assert(!error);
    memory::Memory freshMemory(terms, module->getDataLayout());
    encode::Encoder freshEncoder(terms, freshMemory);
    checks::Checks freshChecks;
    walker::Trace freshTrace;
    walker::Candidates freshCandidates{candidates.list, {}};
    auto freshOpts = opts;
    freshOpts.unwind = k;
    freshOpts.candidates = &freshCandidates;
    error = walker::walk(entry, freshOpts, freshEncoder, freshMemory, freshChecks, freshTrace);
    assert(!error);
    assert(checks.size() == freshChecks.size());
    unsigned seen = 0;
    for (size_t i = 0; i < checks.size(); ++i) {
      auto different = terms.lnot(terms.eq(checks[i].violated, freshChecks[i].violated));
      assert(solver->checkSatAssuming({terms.solverTerm(different)}) == camada::CheckResult::UNSAT);
      if (checks[i].baseCandidate == SIZE_MAX)
        continue;
      unsigned n = checks[i].baseCandidate;
      ++seen;
      bool fails = summarized || n == 1 || (n == 2 && k == 4);
      assert(solver->checkSatAssuming({terms.solverTerm(checks[i].violated)}) ==
             (fails ? camada::CheckResult::SAT : camada::CheckResult::UNSAT));
    }
    // A summary marks all candidates unchecked; explicit visits ignore the
    // fourth, unevaluable candidate. Neither case can export its evidence.
    assert(seen == (summarized ? 4u : 3u));
    auto verdict = solver::decide(terms, checks, true, true, [](const auto &, auto &) {});
    for (size_t i = 0; i < checks.size(); ++i)
      if (checks[i].baseCandidate != SIZE_MAX)
        assert(verdict.status[i] == solver::Status::NotChecked);
    if (k == 4 || summarized) {
      assert(summarized || finished.contains(header));
      assert(verdict.kind == solver::Verdict::Safe);
      bool used;
      auto fresh = solver::decideNonIncremental(terms, checks, true, true,
                                               [](const auto &, auto &) {}, used);
      assert(fresh.kind == solver::Verdict::Safe);
    }
  }
}

// Resuming an inductive step after an unrelated candidate-list edit (shifting
// positions and reallocating the vector) keeps candidate claims aligned by
// stable id and produces the same check formulas as a fresh walk.
static void resumesAcrossUnrelatedCandidateListChange() {
  llvm::LLVMContext ctx;
  llvm::SMDiagnostic diagnostic;
  auto module = llvm::parseAssemblyString(R"IR(target datalayout = "e-p:64:64-i64:64-n8:16:32:64"
target triple = "x86_64-unknown-linux-gnu"
declare i32 @__VERIFIER_nondet_uint()
declare void @__VERIFIER_assert(i32)
define void @other() {
entry:
  br label %oloop
oloop:
  %y = phi i32 [0, %entry], [%ynext, %obody]
  %c = call i32 @__VERIFIER_nondet_uint()
  %m = icmp ne i32 %c, 0
  br i1 %m, label %obody, label %oexit
obody:
  %ynext = add i32 %y, 1
  br label %oloop
oexit:
  ret void
}
define i32 @main() {
entry:
  br label %loop
loop:
  %x = phi i32 [0, %entry], [%next, %body]
  %choice = call i32 @__VERIFIER_nondet_uint()
  %more = icmp ne i32 %choice, 0
  br i1 %more, label %body, label %exit
body:
  %ok = icmp ne i32 %x, 3
  %assert = zext i1 %ok to i32
  call void @__VERIFIER_assert(i32 %assert)
  %zero = icmp eq i32 %x, 0
  %next = select i1 %zero, i32 1, i32 0
  br label %loop
exit:
  call void @other()
  ret i32 0
}
)IR", diagnostic, ctx);
  assert(module);
  auto &entry = *module->getFunction("main");
  auto &other = *module->getFunction("other");
  const auto *mainHeader = &*std::next(entry.begin());
  const auto *otherHeader = &*std::next(other.begin());
  auto headers = walker::inductionHeaders(entry);
  assert(headers.size() == 2);
  auto created = solver::create(camada::SolverKind::Bitwuzla, true);
  assert(created);
  auto solver = std::move(*created);
  encode::Terms terms(*solver);
  memory::Memory memory(terms, module->getDataLayout());
  encode::Encoder encoder(terms, memory);
  checks::Checks checks;
  walker::Trace trace;
  auto range = [](unsigned lo, unsigned hi) {
    return llvm::ConstantRange(llvm::APInt(32, lo), llvm::APInt(32, hi));
  };
  walker::Candidates candidates;
  candidates.list.push_back({otherHeader, {{&otherHeader->front(), llvm::APInt(32, 1)}},
                             {range(0, 4)}});
  candidates.list.push_back({mainHeader, {{&mainHeader->front(), llvm::APInt(32, 1)}},
                             {range(0, 2)}});
  walker::Options opts;
  opts.candidates = &candidates;
  opts.induction = 1;
  opts.inductionHeader = mainHeader;
  opts.summarise = false;
  opts.showIterations = false;
  walker::Incremental walk(entry, opts, encoder, memory, checks, trace);
  assert(!walk.advance(1));
  assert(walk.resumable());
  assert(candidates.checks.size() == 2);
  assert(candidates.checks[0] == SIZE_MAX && candidates.checks[1] != SIZE_MAX);
  // Drop the unrelated candidate at position 0 and force reallocation by
  // inserting extra unrelated candidates at the front.
  auto mainCand = candidates.list[1];
  auto mainEv = candidates.evidence[1];
  auto mainChk = candidates.checks[1];
  candidates.list.clear();
  for (unsigned i = 0; i < 8; ++i)
    candidates.list.push_back({otherHeader, {{&otherHeader->front(), llvm::APInt(32, 1)}},
                               {range(0, i + 1)}});
  candidates.list.push_back(mainCand);
  candidates.checks.assign(candidates.list.size(), SIZE_MAX);
  candidates.checks.back() = mainChk;
  candidates.evidence.assign(candidates.list.size(), {});
  candidates.evidence.back() = mainEv;
  for (unsigned k : {2u, 4u}) {
    assert(!walk.advance(k));
    assert(walk.resumable());
    memory::Memory freshMemory(terms, module->getDataLayout());
    encode::Encoder freshEncoder(terms, freshMemory);
    checks::Checks freshChecks;
    walker::Trace freshTrace;
    walker::Candidates freshCandidates{candidates.list, {}};
    walker::Options freshOpts = opts;
    freshOpts.induction = k;
    freshOpts.candidates = &freshCandidates;
    assert(!walker::walk(entry, freshOpts, freshEncoder, freshMemory, freshChecks, freshTrace));
    assert(checks.size() == freshChecks.size());
    for (size_t i = 0; i < checks.size(); ++i) {
      auto different = terms.lnot(terms.eq(checks[i].violated, freshChecks[i].violated));
      assert(solver->checkSatAssuming({terms.solverTerm(different)}) == camada::CheckResult::UNSAT);
    }
    assert(candidates.checks == freshCandidates.checks);
    assert(candidates.checks.back() != SIZE_MAX);
    assert(candidates.evidence.back().entryChecked && candidates.evidence.back().stepChecked);
  }
}

static void baseHeaderObservations(bool guarded) {
  llvm::LLVMContext ctx;
  llvm::SMDiagnostic diagnostic;
  std::string ir = R"(
target datalayout = "e-p:64:64-i64:64-n8:16:32:64"
@g = global i32 3
declare i32 @__VERIFIER_nondet_uint()
define i32 @main(i32 %argument) {
entry:
  %unknown = call i32 @__VERIFIER_nondet_uint()
  %take = icmp ne i32 %unknown, 0
  br label %loop
loop:
  %x = phi i32 [0, %entry], [%next, %body]
  %y = phi i32 [%unknown, %entry], [%y, %body]
  %more = icmp ult i32 %x, 3
  br i1 %more, label %body, label %exit
body:
  store i32 9, ptr @g
  %next = add i32 %x, 1
  br label %loop
exit:
  ret i32 0
}
)";
  if (guarded)
    ir.replace(ir.find("br label %loop"), std::string("br label %loop").size(),
               "br i1 %take, label %loop, label %exit");
  auto module = llvm::parseAssemblyString(ir, diagnostic, ctx);
  assert(module);
  auto &entry = *module->getFunction("main");
  auto *header = &*std::next(entry.begin());
  auto *x = &header->front();
  auto *y = &*std::next(header->begin());
  auto *g = module->getGlobalVariable("g");
  walker::Candidates candidates;
  for (const llvm::Value *v : std::vector<const llvm::Value *>{x, y, g})
    candidates.list.push_back({header, {{v, llvm::APInt(32, 1)}},
                              {llvm::ConstantRange(llvm::APInt(32, 0), llvm::APInt(32, 10))}});
  auto created = solver::create(camada::SolverKind::Bitwuzla, true);
  assert(created);
  auto solver = std::move(*created);
  encode::Terms terms(*solver);
  memory::Memory memory(terms, module->getDataLayout());
  encode::Encoder encoder(terms, memory);
  checks::Checks checks;
  walker::Trace trace;
  walker::Options opts;
  opts.unwind = 1;
  opts.candidates = &candidates;
  opts.showIterations = false;
  opts.summarise = false;
  walker::Incremental walk(entry, opts, encoder, memory, checks, trace);
  for (unsigned k : {1u, 2u}) {
    auto error = walk.advance(k);
    assert(!error);
    const auto &visits = candidates.baseVisits.at(header);
    assert(visits.size() == 1);
    assert(*terms.constant(visits.front().values.at(x)) == llvm::APInt(32, k));
    assert(*terms.constant(visits.front().values.at(g)) == llvm::APInt(32, 9));
    assert(!terms.constant(visits.front().values.at(y)));
    const auto &first = candidates.firstBaseVisits.at(header);
    assert(first.size() == 1);
    assert(*terms.constant(first.front().values.at(x)) == llvm::APInt(32, 0));
    assert(*terms.constant(first.front().values.at(g)) == llvm::APInt(32, 3));
    analysis::Candidate entryFailure{header, {{g, llvm::APInt(32, 1)}},
        {llvm::ConstantRange(llvm::APInt(32, 5), llvm::APInt(32, 10))}};
    auto firstBad = walker::candidateViolationAt(entryFailure, first.front(), terms);
    auto lastBad = walker::candidateViolationAt(entryFailure, visits.front(), terms);
    assert(firstBad && *firstBad == first.front().guard);
    assert(lastBad && terms.isFalse(*lastBad));
    checks::Checks entryChecks{{checks::Property::Assertion, {}, "entry", "", 0, *firstBad}};
    auto ignore = [](const checks::Check &, solver::Model &) {};
    assert(solver::decide(terms, entryChecks, false, false, ignore).kind == solver::Verdict::Violated);
    analysis::Candidate probe{header, {{g, llvm::APInt(32, 1)}},
                              {llvm::ConstantRange(llvm::APInt(32, 0), llvm::APInt(32, 4))}};
    auto violated = walker::candidateViolationAt(probe, visits.front(), terms);
    assert(violated && *violated == visits.front().guard);
    // A wrapping interval covers every literal on the shared choice DAG.
    // An uncovered or symbolic arm must still have its precise guard.
    auto merged = visits.front();
    auto input = merged.values.at(y);
    auto bit = [&](unsigned n) {
      return terms.eq(terms.extract(input, n, n), terms.bv(1, 1));
    };
    auto shared = terms.ite(bit(0), terms.bv(-2, 32), terms.bv(0, 32));
    auto left = terms.ite(bit(1), terms.bv(1, 32), shared);
    probe.allowed = {llvm::ConstantRange(llvm::APInt(32, -2, true), llvm::APInt(32, 2))};
    for (auto arm : {terms.bv(-1, 32), terms.bv(2, 32), input}) {
      merged.values[g] = terms.ite(bit(2), left, terms.ite(bit(3), shared, arm));
      auto bad = walker::candidateViolationAt(probe, merged, terms);
      assert(bad);
      if (arm == terms.bv(-1, 32))
        assert(terms.isFalse(*bad));
      auto path = terms.land(terms.lnot(bit(2)), terms.lnot(bit(3)));
      auto outside = terms.uge(terms.add(arm, terms.bv(2, 32)), terms.bv(4, 32));
      auto expected = terms.land(merged.guard, terms.land(path, outside));
      assert(solver->checkSatAssuming({terms.solverTerm(terms.lnot(terms.eq(*bad, expected)))}) ==
             camada::CheckResult::UNSAT);
    }
    probe.modulus = llvm::APInt(32, 2);
    probe.allowed = {llvm::ConstantRange(llvm::APInt(32, 1))};
    violated = walker::candidateViolationAt(probe, visits.front(), terms);
    assert(violated && terms.isFalse(*violated));
    // A guard is part of the claim. x <=s x holds, so the claim is as
    // above, and a value the visit did not record leaves it unscreened.
    probe.ifSignedLE = {{x, x}};
    violated = walker::candidateViolationAt(probe, visits.front(), terms);
    assert(violated && terms.isFalse(*violated));
    probe.ifSignedLE = {{x, entry.getArg(0)}};
    assert(!walker::candidateViolationAt(probe, visits.front(), terms));
    if (guarded) {
      assert(!candidates.entryValues.contains(header));
      assert(!terms.isTrue(visits.front().guard));
    } else {
      const auto &values = candidates.entryValues.at(header);
      assert(values.at(x) == llvm::APInt(32, 0));
      assert(values.at(g) == llvm::APInt(32, 3));
      assert(!values.contains(y));
    }
  }
  candidates.observeBaseHeaders = false;
  candidates.entryValues.clear();
  candidates.baseVisits.clear();
  candidates.firstBaseVisits.clear();
  auto error = walk.advance(4);
  assert(!error);
  assert(candidates.entryValues.empty() && candidates.baseVisits.empty());
  assert(candidates.firstBaseVisits.empty());
  assert(terms.constraintsEpoch() == 0);
}

// The same object ID has different sizes on successive walks. A stale
// table row would make the second walk inconsistent. A stale layout flag
// would let the prefix object take address zero after the pop.
static void suffixConstraints(bool tablesInPrefix, bool renew) {
  auto created = solver::create(camada::SolverKind::Bitwuzla, true, true);
  assert(created);
  auto s = std::move(*created);
  encode::Terms t(*s);
  t.abstractDivisions();
  llvm::DataLayout dl("e-p:64:64-i64:64");
  memory::Memory mem(t, dl);
  auto word = [&](unsigned x) { return t.bv(x, 64); };
  auto prefix = mem.allocate(word(8), 8, t.boolean(true), false);
  auto id = t.symbol("opaque", s->mkBVSort(mem.object(prefix).width()));
  auto pointer = mem.ptr(id, word(0));
  if (tablesInPrefix) {
    mem.size(id);
    mem.address(pointer);
  }
  auto x = t.symbol("x", s->mkBVSort(64));
  t.addConstraint(t.ule(x, word(20)));
  auto objects = mem.markObjects();
  auto layout = mem.markLayout();
  auto mark = t.markConstraints();
  auto sat = [&](encode::Term condition) {
    return s->checkSatAssuming({t.solverTerm(condition)});
  };
  auto allocate = [&](unsigned bytes) {
    auto p = mem.allocate(word(bytes), 8, t.boolean(true));
    auto address = mem.address(p);
    auto match = t.eq(id, mem.object(p));
    auto rows = t.land(t.eq(mem.size(id), word(bytes)), t.eq(mem.address(pointer), address));
    assert(sat(match) == camada::CheckResult::SAT);
    assert(sat(t.land(match, t.lnot(rows))) == camada::CheckResult::UNSAT);
    return p;
  };
  auto old = allocate(16);
  auto zero = t.eq(mem.address(prefix), word(0));
  assert(sat(zero) == camada::CheckResult::UNSAT);
  t.addConstraint(t.eq(x, word(7)));
  auto q = t.udiv(x, word(3));
  auto bits = s->mkBVSort(64);
  auto sort = s->mkArraySort(bits, bits);
  auto array = t.lambda(sort, "identity", [](encode::Term i) { return i; });
  auto choose = t.symbol("choose", s->mkBoolSort());
  auto joined = t.ite(choose, array, t.symbol("other", sort));
  auto read = t.select(joined, x);
  auto nine = t.eq(x, word(9));
  assert(sat(nine) == camada::CheckResult::UNSAT);
  if (renew)
    t.renew();
  t.rollbackConstraints(mark);
  mem.rollbackObjects(objects);
  mem.rollbackLayout(std::move(layout));
  assert(sat(zero) == camada::CheckResult::SAT);
  assert(mem.object(allocate(24)) == mem.object(old));
  assert(sat(t.eq(mem.address(prefix), word(0))) == camada::CheckResult::UNSAT);
  assert(sat(nine) == camada::CheckResult::SAT);
  assert(sat(t.eq(x, word(21))) == camada::CheckResult::UNSAT);
  assert(t.select(joined, x) == read);
  assert(sat(t.land(choose, t.lnot(t.eq(read, x)))) == camada::CheckResult::UNSAT);
  assert(t.udiv(x, word(3)) == q);
  assert(sat(t.land(nine, t.lnot(t.eq(q, word(3))))) == camada::CheckResult::UNSAT);
}

// A loop containing a direct global load is eligible for endless-loop
// pruning only when initialization checks are off. Reuse the module across
// fresh solvers and change the policy in both directions.
static void cachePolicies() {
  llvm::LLVMContext ctx;
  llvm::SMDiagnostic diagnostic;
  auto module = llvm::parseAssemblyString(R"(
target datalayout = "e-p:64:64-i64:64-n8:16:32:64"
target triple = "x86_64-unknown-linux-gnu"
@g = global i32 0
define i32 @main() {
entry:
  br label %loop
loop:
  %value = load i32, ptr @g
  br label %loop
}
)", diagnostic, ctx);
  assert(module);
  walker::ModuleCache cache;
  for (bool check : {false, true, false, true}) {
    auto solver = solver::create(camada::SolverKind::Bitwuzla, true);
    assert(solver);
    encode::Terms terms(**solver);
    memory::Memory memory(terms, module->getDataLayout(), check);
    encode::Encoder encoder(terms, memory);
    checks::Checks claims;
    walker::Trace trace;
    walker::Options opts;
    opts.unwind = 2;
    opts.showIterations = false;
    opts.uninitCheck = check;
    opts.moduleCache = &cache;
    auto error = walker::walk(*module->getFunction("main"), opts, encoder, memory, claims, trace);
    assert(!error);
    assert(llvm::any_of(claims, [](const auto &c) {
      return c.property == checks::Property::Unwinding;
    }) == check);
  }
}

// Proving the current disjunction must leave the trace and live checks
// unchanged. Only an identical saved disjunction can be retired on resume.
static void provedBasePrefix() {
  llvm::LLVMContext ctx;
  llvm::SMDiagnostic diagnostic;
  auto module = llvm::parseAssemblyString(R"(
target datalayout = "e-p:64:64-i64:64-n8:16:32:64"
target triple = "x86_64-unknown-linux-gnu"
declare i32 @__VERIFIER_nondet_uint()
declare void @__VERIFIER_assert(i32)
define i32 @main() {
entry:
  %a = call i32 @__VERIFIER_nondet_uint()
  %aa = mul i32 %a, %a
  %ok = icmp ne i32 %aa, 2
  %x = zext i1 %ok to i32
  call void @__VERIFIER_assert(i32 %x)
  %b = call i32 @__VERIFIER_nondet_uint()
  %bb = mul i32 %b, %b
  %safe = icmp ne i32 %bb, 2
  %y = zext i1 %safe to i32
  call void @__VERIFIER_assert(i32 %y)
  br label %loop
loop:
  %v = call i32 @__VERIFIER_nondet_uint()
  %done = icmp eq i32 %v, 0
  br i1 %done, label %exit, label %loop
exit:
  ret i32 0
}
)", diagnostic, ctx);
  assert(module);
  auto created = solver::create(camada::SolverKind::Bitwuzla, true);
  assert(created);
  auto backend = std::move(*created);
  encode::Terms terms(*backend);
  memory::Memory memory(terms, module->getDataLayout());
  encode::Encoder encoder(terms, memory);
  checks::Checks checks;
  walker::Trace trace;
  walker::Options opts;
  opts.unwind = 1;
  opts.summarise = opts.showIterations = false;
  walker::Incremental walk(*module->getFunction("main"), opts, encoder, memory, checks, trace);
  auto error = walk.advance(1);
  assert(!error && walk.resumable() && checks.size() >= 3);
  auto first = checks[0].violated, second = checks[1].violated;
  assert(!terms.isFalse(first) && !terms.isFalse(second));
  // Simulate an extra guarded occurrence merged in the replayable suffix.
  auto merged = terms.lor(first, second);
  assert(merged != second);
  checks[1].violated = merged;
  auto verdict = solver::decide(terms, checks, false, true, [](const auto &, auto &) {});
  assert(verdict.kind == solver::Verdict::Violated && verdict.check->boundCut);
  assert(verdict.status[0] == solver::Status::Holds && verdict.status[1] == solver::Status::Holds);
  auto size = trace.size();
  walk.dischargeProgramCheck(0);
  walk.dischargeProgramCheck(1);
  assert(checks[0].violated == first && checks[1].violated == merged && trace.size() == size);
  error = walk.advance(3);
  assert(!error && terms.isFalse(checks[0].violated) && checks[1].violated == second);
}

// The violation of a linear candidate, built over symbols and then given
// every value they can take, against the claim's definition in
// analysis/candidates.h: a wrapping sum, its unsigned remainder, the allowed
// ranges and the signed guard. y may name the same term as x, one that shares
// an addend with it, or a constant, and b is narrower than the sum.
static void linearClaims(unsigned w, llvm::ArrayRef<unsigned> coefficients) {
  using llvm::APInt, llvm::ConstantRange;
  llvm::LLVMContext ctx;
  llvm::Module module("claims", ctx);
  auto *wide = llvm::IntegerType::get(ctx, w), *bit = llvm::Type::getInt1Ty(ctx);
  auto *f = llvm::Function::Create(llvm::FunctionType::get(wide, {wide, wide, bit}, false),
                                   llvm::GlobalValue::ExternalLinkage, "f", module);
  auto *header = llvm::BasicBlock::Create(ctx, "", f);
  const llvm::Value *x = f->getArg(0), *y = f->getArg(1), *b = f->getArg(2);
  const llvm::Value *two = llvm::ConstantInt::get(wide, 2);
  auto created = solver::create(camada::SolverKind::Bitwuzla, true);
  assert(created);
  auto solver = std::move(*created);
  encode::Terms t(*solver);
  auto X = t.symbol("x", solver->mkBVSort(w)), Y = t.symbol("y", solver->mkBVSort(w));
  auto B = t.symbol("b", solver->mkBoolSort());
  unsigned size = 1u << w;
  auto number = [&](unsigned n) { return APInt(w, n % size); };
  const std::vector<llvm::SmallVector<ConstantRange, 1>> ranges{
      {ConstantRange(number(1))},
      {ConstantRange(number(size - 1), number(2))},
      {ConstantRange(number(0)), ConstantRange(number(size - 1))},
      {ConstantRange::getFull(w)}};
  const std::vector<std::optional<std::pair<const llvm::Value *, const llvm::Value *>>> guards{
      std::nullopt, {{x, y}}, {{two, x}}};
  for (unsigned shape = 0; shape < 4; ++shape) {
    auto second = shape == 0 ? Y : shape == 1 ? X : shape == 2 ? t.add(X, t.bv(1, w)) : t.bv(3, w);
    walker::Candidates::BaseVisit visit{t.boolean(true), {}};
    visit.values = {{x, X}, {y, second}, {b, B}};
    for (unsigned cx : coefficients)
      for (unsigned cy : coefficients)
        for (unsigned cb : {0u, 1u, size - 1})
          for (const auto &allowed : ranges)
            for (unsigned modulus : {0u, 3u})
              for (const auto &guard : guards) {
                analysis::Candidate c{header, {{x, number(cx)}, {y, number(cy)}, {b, number(cb)}},
                                      allowed};
                c.zeroExtendTerms = true;
                if (modulus)
                  c.modulus = number(modulus);
                c.ifSignedLE = guard;
                auto bad = walker::candidateViolationAt(c, visit, t);
                assert(bad);
                // The same sum with every term split into two.
                auto split = c;
                for (auto &[v, k] : split.terms)
                  k -= 1;
                for (const auto *v : {x, y, b})
                  split.terms.push_back({v, number(1)});
                auto badSplit = walker::candidateViolationAt(split, visit, t);
                assert(badSplit);
                for (unsigned vb : {0u, 1u}) {
                  auto atB = t.substitute(*bad, B, t.boolean(vb));
                  auto splitAtB = t.substitute(*badSplit, B, t.boolean(vb));
                  for (unsigned vx = 0; vx < size; ++vx) {
                    auto atX = t.substitute(atB, X, t.bv(vx, w));
                    auto splitAtX = t.substitute(splitAtB, X, t.bv(vx, w));
                    for (unsigned vy = 0; vy < (shape ? 1 : size); ++vy) {
                      unsigned ny = shape == 0 ? vy : shape == 1 ? vx
                                    : shape == 2 ? (vx + 1) % size : 3;
                      unsigned sum = (cx * vx + cy * ny + cb * vb) % size;
                      if (modulus)
                        sum %= modulus;
                      bool in = llvm::any_of(allowed, [&](const ConstantRange &r) {
                        return r.contains(number(sum));
                      });
                      if (guard) {
                        auto value = [&](const llvm::Value *v) {
                          return number(v == x ? vx : v == y ? ny : 2);
                        };
                        in |= !value(guard->first).sle(value(guard->second));
                      }
                      for (const auto &term : {atX, splitAtX}) {
                        auto result = t.substitute(term, Y, t.bv(vy, w));
                        assert(in ? t.isFalse(result) : t.isTrue(result));
                      }
                    }
                  }
                }
              }
  }
  // Without the extension a narrower term leaves the claim unscreened.
  walker::Candidates::BaseVisit visit{t.boolean(true), {}};
  visit.values = {{b, B}};
  analysis::Candidate narrow{header, {{b, number(1)}}, {ConstantRange(number(1))}};
  assert(!walker::candidateViolationAt(narrow, visit, t));
}

int main() {
  linearClaims(2, {0, 1, 2, 3});
  linearClaims(3, {1, 4, 5, 7});
  provedBasePrefix();
  cachePolicies();
  for (bool tablesInPrefix : {false, true})
    for (bool renew : {false, true})
      suffixConstraints(tablesInPrefix, renew);
  baseHeaderObservations(false);
  baseHeaderObservations(true);
  resumesAcrossUnrelatedCandidateListChange();
  baseCandidates();
  baseCandidates(true);
  conditionalCandidateChecks();
  // x stays in {0,1} for the safe machine, and g holds the last x; the
  // false machine counts x up. Each check rests on the other candidates
  // assumed at the havoc: there g in [0,2) follows from x in [0,2), and x in
  // [0,2) from x in [0,1), even for the false machine.
  for (bool callee : {false, true})
    for (bool safe : {true, false}) {
      compare(safe, callee, {});
      compare(safe, callee, {{"x", 0, 2, !safe}, {"g", 0, 2, false}});
      compare(safe, callee, {{"x", 0, 2, false}, {"x", 0, 1, true}});
      compare(safe, callee, {{"x", 1, 2, true}});
    }
  for (bool callee : {false, true})
    for (unsigned target : {0u, 1u})
      for (bool safe : {true, false})
        compare(safe, callee, {}, true, target);
  // The condition is an antecedent, never an assumption on the state.
  // Signed -1<=0 is true, whereas 0<=-1 is false.
  compare(true, false, {{"x", 1, 2, true, Claim::True}});
  compare(false, false, {{"x", 1, 2, false, Claim::False}});
  // Header guards use the same arrival as their arithmetic expression.
  // The first range fails at entry; the second is inductive for the finite
  // machine, but unsigned wrap refutes it in the counting machine.
  for (bool callee : {false, true}) {
    compare(false, callee, {{"x", 1, 2, true, Claim::HeaderPhi}});
    compare(true, callee, {{"x", 0, 2, false, Claim::HeaderPhi}});
    compare(false, callee, {{"x", 0, 2, true, Claim::HeaderPhi}});
  }
  for (auto guard : {Claim::Global, Claim::WrongWidth, Claim::ForeignArgument})
    compare(false, false, {{"x", 1, 2, false, guard, true}});
}
