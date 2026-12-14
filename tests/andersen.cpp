// Field-sensitive Andersen candidates for induction.
#undef NDEBUG
#include "analysis/andersen.h"
#include "analysis/candidates.h"
#include <cassert>
#include <llvm/ADT/STLExtras.h>
#include <llvm/AsmParser/Parser.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/ValueSymbolTable.h>
#include <llvm/Support/SourceMgr.h>

using namespace llvm;
using vereda::analysis::Andersen;

static void check(unsigned bits) {
  LLVMContext context;
  SMDiagnostic error;
  auto module = parseAssemblyString(R"(
    @a = global i32 0
    @b = global i32 0
    @table = global [2 x ptr] [ptr @a, ptr @b]
    @pair = global { i8, ptr } { i8 0, ptr @b }
    declare ptr @malloc(i64)
    declare ptr @opaque()
    define ptr @save(ptr %dst, ptr %p) {
      store ptr %p, ptr %dst
      ret ptr %dst
    }
    define ptr @main(i32 %i, i1 %cond) {
      %minus = getelementptr i8, ptr @a, i32 -1
      %back = getelementptr i8, ptr %minus, i32 1
      %slot = alloca ptr
      %indirect = alloca ptr
      %old = getelementptr [2 x ptr], ptr @table, i32 0, i32 1
      %one = load ptr, ptr %old
      %other = getelementptr {i8, ptr}, ptr @pair, i32 0, i32 1
      %field = load ptr, ptr %other
      %masked = and i32 %i, 1
      %idx = zext i32 %masked to i64
      %addr = getelementptr ptr, ptr @table, i64 %idx
      %pick = select i1 %cond, ptr %other, ptr @table
      %both = load ptr, ptr %pick
      %p = call ptr @save(ptr %slot, ptr @a)
      %q = call ptr @save(ptr %slot, ptr %field)
      store ptr %p, ptr %indirect
      %r = load ptr, ptr %indirect
      %ret = load ptr, ptr %r
      %heap = call ptr @malloc(i64 8)
      %top = call ptr @opaque()
      br label %loop
    loop:
      %cycle = phi ptr [ %ret, %0 ], [ %next, %loop ]
      %item = load ptr, ptr %addr
      store i32 1, ptr %item
      %next = select i1 %cond, ptr %cycle, ptr null
      br i1 %cond, label %loop, label %end
    end:
      ret ptr %cycle
    }
  )",
                                    error, context);
  assert(module);
  module->setDataLayout(bits == 32 ? "e-p:32:32" : "e-p:64:64");
  auto *main = module->getFunction("main");
  auto var = [&](StringRef name) {
    auto *p = main->getValueSymbolTable()->lookup(name);
    assert(p);
    return p;
  };
  Andersen graph(*main);
  using T = Andersen::Target;
  T a{module->getNamedGlobal("a"), 0}, b{module->getNamedGlobal("b"), 0};
  T nil{nullptr, 0}, heap{var("heap"), 0};
  auto has = [&](StringRef name, std::initializer_list<T> want) {
    auto actual = graph.hints(var(name));
    assert(actual.size() == want.size());
    for (auto t : want)
      assert(is_contained(actual, t));
  };
  has("back", {a});
  has("one", {b});
  has("field", {b});
  has("item", {a, b});
  has("ret", {a, b});
  has("cycle", {a, b, nil});
  has("heap", {heap, nil});
  has("top", {});

  // The back edge supplies null. Only tracking the stores through save()
  // and the two loads in the entry block supplies the global addresses.
  auto proposals = vereda::analysis::reachableCandidates(*main);
  // No dominating store to a computed address is needed to propose
  // object membership for the two slots of the initialized table.
  unsigned objects = 0;
  for (auto &c : proposals)
    if (c.objectsOnly) {
      assert(is_contained(*c.addresses, a.first) && is_contained(*c.addresses, b.first));
      ++objects;
    }
  assert(objects == 2);
  auto it = find_if(proposals, [&](const auto &c) { return c.pointer == var("cycle"); });
  assert(it != proposals.end() && it->addresses);
  assert(is_contained(*it->addresses, a.first));
  assert(is_contained(*it->addresses, b.first));
}

int main() {
  check(32);
  check(64);
}
