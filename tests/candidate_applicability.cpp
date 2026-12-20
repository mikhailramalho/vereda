// Candidate generators are not a source-language input channel. Exercise the
// consumer contract directly, including shapes no current generator emits.
// Rejection must neither add an obligation nor silently assume a false claim.
#undef NDEBUG
#include "solver/solver.h"
#include "walker/walker.h"
#include <llvm/AsmParser/Parser.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/Instructions.h>
#include <llvm/Support/SourceMgr.h>
#include <cassert>
#include <functional>
#include <string_view>

using namespace vereda;

static void exercise(unsigned bits, bool safe) {
  llvm::LLVMContext ctx;
  llvm::SMDiagnostic diagnostic;
  std::string ir = "target datalayout = \"e-p:" + std::to_string(bits) + ":" +
                   std::to_string(bits) + "-i64:64-n8:16:32:64\"\n";
  ir += R"IR(
@wide = global i64 0
declare void @reach_error()
declare i32 @__VERIFIER_nondet_uint()
define void @foreign(i32 %arg) { ret void }
define i32 @main() {
entry:
  br label %head
head:
  %i = phi i32 [0, %entry], [%next, %body]
  %choice = call i32 @__VERIFIER_nondet_uint()
  %more = icmp ne i32 %choice, 0
  br i1 %more, label %body, label %exit
body:
  %bodyphi = phi i32 [%i, %head]
  %next = add i32 %i, 1
)IR";
  ir += safe ? "  %bad = icmp ne i32 %i, %i\n" : "  %bad = icmp eq i32 %i, 50\n";
  ir += R"IR(
  br i1 %bad, label %error, label %head
error:
  call void @reach_error()
  ret i32 0
exit:
  ret i32 0
unreachable:
  %unavailable = add i32 1, 2
  ret i32 %unavailable
}
)IR";
  auto module = llvm::parseAssemblyString(ir, diagnostic, ctx);
  assert(module);
  auto &main = *module->getFunction("main");
  auto *header = &*std::next(main.begin());
  const llvm::Value *phi = &header->front();
  auto *body = &*std::next(main.begin(), 2);
  auto *unavailable = &main.back().front();
  auto *zero = llvm::ConstantInt::get(llvm::Type::getInt32Ty(ctx), 0);
  auto *one = llvm::ConstantInt::get(llvm::Type::getInt32Ty(ctx), 1);
  auto *wide = llvm::ConstantInt::get(llvm::Type::getInt64Ty(ctx), 1);
  using Candidate = analysis::Candidate;
  Candidate valid{header, {{phi, llvm::APInt(32, 1)}},
                  {llvm::ConstantRange::getFull(32)}};
  using Edit = std::function<void(Candidate &)>;
  std::vector<std::pair<const char *, Edit>> edits{
      {"candidate-header", [&](auto &c) {
         c.header = &main.getEntryBlock();
         c.terms[0].first = one; // do not also trip the PHI-dominance check
       }},
      {"candidate-terms", [](auto &c) { c.terms.clear(); }},
      {"candidate-allowed", [](auto &c) { c.allowed.clear(); }},
      {"candidate-range-width", [](auto &c) { c.allowed.push_back(llvm::ConstantRange::getFull(16)); }},
      {"candidate-coefficient", [](auto &c) { c.terms[0].second = llvm::APInt(16, 1); }},
      {"candidate-global-width", [&](auto &c) { c.terms[0].first = module->getNamedGlobal("wide"); }},
      {"candidate-width", [&](auto &c) { c.terms[0].first = wide; }},
      {"candidate-dominance", [&](auto &c) { c.terms[0].first = &*std::next(body->begin()); }},
      {"candidate-kind", [&](auto &c) { c.terms[0].first = llvm::UndefValue::get(zero->getType()); }},
      {"candidate-modulus", [](auto &c) { c.modulus = llvm::APInt(32, 0); }},
      {"candidate-modulus-width", [](auto &c) { c.modulus = llvm::APInt(16, 3); }},
      {"candidate-signed-width", [&](auto &c) {
         auto *b = llvm::ConstantInt::getTrue(ctx);
         c.terms = {{b, llvm::APInt(1, 1)}};
         c.allowed = {llvm::ConstantRange::getFull(1)};
         c.ifSignedLE = {{b, b}};
       }},
      {"candidate-condition-invariant", [&](auto &c) { c.ifSignedLE = {{&body->front(), zero}}; }},
      {"candidate-condition-dominance", [&](auto &c) { c.ifSignedLE = {{unavailable, zero}}; }},
      {"candidate-condition-owner", [&](auto &c) {
         c.ifSignedLE = {{module->getFunction("foreign")->getArg(0), zero}};
       }},
      {"candidate-product-header", [&](auto &c) {
         c.header = &main.getEntryBlock();
         c.positiveProduct = {{one, one}};
       }},
      {"candidate-product-types", [&](auto &c) { c.positiveProduct = {{one, wide}}; }},
      {"candidate-product-integer", [&](auto &c) {
         auto *f = llvm::ConstantFP::get(llvm::Type::getFloatTy(ctx), 1.0);
         c.positiveProduct = {{f, f}};
       }},
      {"candidate-product-dominance", [&](auto &c) { c.positiveProduct = {{phi, one}}; }},
  };
  // Positive controls prevent rejection of every proposal in either branch.
  edits.push_back({"valid", [](auto &) {}});
  edits.push_back({"valid-condition", [&](auto &c) { c.ifSignedLE = {{zero, one}}; }});
  edits.push_back({"valid-header-condition", [&](auto &c) { c.ifSignedLE = {{phi, zero}}; }});
  edits.push_back({"valid-product", [&](auto &c) { c.positiveProduct = {{one, one}}; }});
  for (const auto &[name, edit] : edits) {
    auto created = solver::create(camada::SolverKind::Bitwuzla, true);
    assert(created);
    auto solver = std::move(*created);
    encode::Terms terms(*solver);
    memory::Memory mem(terms, module->getDataLayout());
    encode::Encoder encoder(terms, mem);
    checks::Checks checks;
    walker::Trace trace;
    walker::Candidates candidates;
    candidates.list.push_back(valid);
    edit(candidates.list.back());
    walker::Options opts;
    opts.induction = 1;
    opts.summarise = false;
    opts.showIterations = false;
    opts.candidates = &candidates;
    auto error = walker::walk(main, opts, encoder, mem, checks, trace);
    if (error) {
      llvm::errs() << name << ": " << llvm::toString(std::move(error)) << "\n";
      assert(false && "malformed candidate must be ignored before encoding");
    }
    assert(candidates.checks.size() == 1);
    bool accepted = std::string_view(name).starts_with("valid");
    if ((candidates.checks[0] != SIZE_MAX) != accepted)
      llvm::errs() << name << ": unexpected candidate acceptance\n";
    assert((candidates.checks[0] != SIZE_MAX) == accepted);
    auto bad = terms.boolean(false);
    for (const auto &check : checks)
      if (check.comment == "reach_error")
        bad = terms.lor(bad, check.violated);
    assert(solver->checkSatAssuming({terms.solverTerm(bad)}) ==
           (safe ? camada::CheckResult::UNSAT : camada::CheckResult::SAT));
    assert(solver->checkSatAssuming({}) == camada::CheckResult::SAT);
  }
}

int main() {
  for (unsigned bits : {32u, 64u})
    for (bool safe : {false, true})
      exercise(bits, safe);
}
