// Candidate::describe(ModuleSlotTracker &) matches Candidate::describe()
// byte-for-byte across named, unnamed, constant, global, and multi-function
// values, and scales linearly over 1,600 unnamed header-phi candidates.
#undef NDEBUG
#include "analysis/candidates.h"
#include <llvm/AsmParser/Parser.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/GlobalVariable.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/ModuleSlotTracker.h>
#include <llvm/Support/SourceMgr.h>
#include <cassert>
#include <chrono>
#include <string>
#include <vector>

using namespace llvm;
using namespace vereda::analysis;

static LLVMContext ctx;

static std::unique_ptr<Module> parse(const std::string &ir) {
  SMDiagnostic diag;
  auto m = parseAssemblyString(ir, diag, ctx);
  assert(m);
  return m;
}

static void checkEquivalence() {
  // Module with an unnamed global (@0), a named global (@g), and two functions
  // mixing named and unnamed arguments, phis, and instructions.
  auto m = parse(R"(
@0 = global i32 0
@g = global i32 7

define i32 @f1(i32 %0, i32 %named_arg) {
  br label %2
2:
  %3 = phi i32 [ 0, %1 ], [ %5, %2 ]
  %named_phi = phi i32 [ %named_arg, %1 ], [ %named_next, %2 ]
  %4 = add i32 %3, %0
  %5 = add i32 %3, 1
  %named_next = add i32 %named_phi, 2
  %6 = icmp slt i32 %3, 10
  br i1 %6, label %2, label %7
7:
  ret i32 %4
}

define i32 @f2(i32 %0) {
  br label %2
2:
  %3 = phi i32 [ %0, %1 ], [ %4, %2 ]
  %4 = add i32 %3, 1
  %5 = icmp slt i32 %3, 5
  br i1 %5, label %2, label %6
6:
  ret i32 %3
}
)");

  Function &f1 = *m->getFunction("f1");
  Function &f2 = *m->getFunction("f2");
  BasicBlock *h1 = &*std::next(f1.begin());
  BasicBlock *h2 = &*std::next(f2.begin());

  Argument *f1UnnamedArg = f1.getArg(0);
  Argument *f1NamedArg = f1.getArg(1);
  auto h1It = h1->begin();
  PHINode *f1UnnamedPhi = cast<PHINode>(&*h1It++);
  PHINode *f1NamedPhi = cast<PHINode>(&*h1It++);

  Argument *f2UnnamedArg = f2.getArg(0);
  PHINode *f2UnnamedPhi = cast<PHINode>(&h2->front());

  GlobalVariable *unnamedGlobal = m->global_empty() ? nullptr : &*m->global_begin();
  GlobalVariable *namedGlobal = m->getNamedGlobal("g");
  assert(unnamedGlobal && !unnamedGlobal->hasName());
  assert(namedGlobal && namedGlobal->getName() == "g");

  auto *c0 = ConstantInt::get(Type::getInt32Ty(ctx), 0);
  auto *c5 = ConstantInt::get(Type::getInt32Ty(ctx), 5);
  APInt one(32, 1), two(32, 2), negOne(32, -1, true);
  ConstantRange r1(APInt(32, 0), APInt(32, 10));
  ConstantRange r2(APInt(32, 20), APInt(32, 30));

  // Interleave f1 and f2 candidates to exercise function switching in mst.
  std::vector<Candidate> cs;
  cs.push_back(Candidate{h1, {{f1UnnamedPhi, one}, {f1NamedPhi, negOne}}, {r1}});
  cs.push_back(Candidate{h2, {{f2UnnamedPhi, one}, {f2UnnamedArg, negOne}}, {r1}});
  cs.push_back(Candidate{h1, {{f1UnnamedArg, two}, {c5, one}}, {r1, r2}, APInt(32, 3),
                         std::make_pair(f1UnnamedArg, f1NamedArg)});
  cs.push_back(Candidate{h1, {{unnamedGlobal, one}, {namedGlobal, negOne}}, {r1},
                         std::nullopt, std::make_pair(c0, unnamedGlobal)});
  cs.push_back(Candidate{h2, {{f2UnnamedPhi, one}, {c0, negOne}}, {r2},
                         std::nullopt, std::make_pair(f2UnnamedArg, c5)});

  ModuleSlotTracker mst(m.get(), /*ShouldInitializeAllMetadata=*/false);
  for (const Candidate &c : cs)
    assert(c.describe(mst) == c.describe());

  // Spot-check exact formatting of unnamed, named, global, and constant values.
  assert(cs[0].describe(mst) == "%3 + -1*%named_phi in [0,10)");
  assert(cs[1].describe(mst) == "%3 + -1*%0 in [0,10)");
  assert(cs[2].describe(mst) ==
         "if %0 <=s %named_arg then 2*%0 + 5 urem 3 in [0,10) or [20,30)");
  assert(cs[3].describe(mst) == "if 0 <=s @0 then @0 + -1*@g in [0,10)");
  assert(cs[4].describe(mst) == "if %0 <=s 5 then %3 + -1*0 in [20,30)");
}

static void checkLargeScale() {
  constexpr unsigned N = 1600;
  std::string ir = "define i32 @main() {\n  br label %1\n1:\n";
  unsigned body = N + 3;
  unsigned exit = 2 * N + 4;
  for (unsigned i = 0; i < N; ++i)
    ir += "  %" + std::to_string(2 + i) + " = phi i32 [ 0, %0 ], [ %" +
          std::to_string(body + 1 + i) + ", %" + std::to_string(body) + " ]\n";
  ir += "  %" + std::to_string(N + 2) + " = icmp slt i32 %2, 100\n";
  ir += "  br i1 %" + std::to_string(N + 2) + ", label %" + std::to_string(body) +
        ", label %" + std::to_string(exit) + "\n";
  ir += std::to_string(body) + ":\n";
  for (unsigned i = 0; i < N; ++i)
    ir += "  %" + std::to_string(body + 1 + i) + " = add i32 %" +
          std::to_string(2 + i) + ", 1\n";
  ir += "  br label %1\n";
  ir += std::to_string(exit) + ":\n  ret i32 %2\n}\n";

  auto m = parse(ir);
  Function &f = *m->getFunction("main");
  BasicBlock *head = &*std::next(f.begin());

  std::vector<const PHINode *> phis;
  for (const PHINode &p : head->phis())
    phis.push_back(&p);
  assert(phis.size() == N);

  APInt one(32, 1), negOne(32, -1, true);
  ConstantRange zero(APInt(32, 0), APInt(32, 1));
  std::vector<Candidate> cs;
  cs.reserve(N);
  for (unsigned i = 0; i < N; ++i)
    cs.push_back(Candidate{head, {{phis[0], one}, {phis[i], negOne}}, {zero}});

  auto t0 = std::chrono::steady_clock::now();
  ModuleSlotTracker mst(m.get(), /*ShouldInitializeAllMetadata=*/false);
  std::vector<std::string> out;
  out.reserve(N);
  for (const Candidate &c : cs)
    out.push_back(c.describe(mst));
  auto elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(
                       std::chrono::steady_clock::now() - t0)
                       .count();

  assert(out.size() == N);
  assert(out.front() == cs.front().describe());
  assert(out[N / 2] == cs[N / 2].describe());
  assert(out.back() == cs.back().describe());
  assert(out.front() == "%2 + -1*%2 in [0,1)");
  assert(out.back() == "%2 + -1*%" + std::to_string(N + 1) + " in [0,1)");
  // Shared ModuleSlotTracker takes ~1-2 ms; unshared takes >700 ms.
  assert(elapsedMs < 500);
}

int main() {
  checkEquivalence();
  checkLargeScale();
  return 0;
}
