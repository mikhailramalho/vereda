// Inclusion constraints, byte offsets and the separate slot proof.
#undef NDEBUG
#include "analysis/andersen.h"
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
    @large = global [128 x ptr] zeroinitializer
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
      %slot = alloca ptr
      %indirect = alloca ptr
      %old = getelementptr [2 x ptr], ptr @table, i32 0, i32 1
      %one = load ptr, ptr %old
      %other = getelementptr {i8, ptr}, ptr @pair, i32 0, i32 1
      %field = load ptr, ptr %other
      %masked = and i32 %i, 1
      %idx = zext i32 %masked to i64
      %addr = getelementptr ptr, ptr @table, i64 %idx
      %item = load ptr, ptr %addr
      %pick = select i1 %cond, ptr %other, ptr @table
      %both = load ptr, ptr %pick
      %p = call ptr @save(ptr %slot, ptr @a)
      %q = call ptr @save(ptr %slot, ptr %field)
      store ptr %p, ptr %indirect
      %r = load ptr, ptr %indirect
      %ret = load ptr, ptr %r
      %heap = call ptr @malloc(i64 8)
      %top = call ptr @opaque()
      %mixed = select i1 %cond, ptr %old, ptr %top
      %maybe = load ptr, ptr %mixed
      %unbounded = getelementptr inbounds ptr, ptr @table, i32 %i
      %bad = load ptr, ptr %unbounded
      %largeIndex = and i32 %i, 127
      %big = getelementptr ptr, ptr @large, i32 %largeIndex
      %many = load ptr, ptr %big
      %wide = and i32 %i, 3
      %outside = getelementptr ptr, ptr @table, i32 %wide
      %past = load ptr, ptr %outside
      %negative = getelementptr ptr, ptr @table, i1 %cond
      %before = load ptr, ptr %negative
      br label %loop
    loop:
      %cycle = phi ptr [ %ret, %0 ], [ %next, %loop ]
      %next = select i1 %cond, ptr %cycle, ptr null
      %dependent = load ptr, ptr %cycle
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
  auto slots = [&](StringRef name) { return Andersen::globalSlots(*cast<LoadInst>(var(name))); };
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
  has("one", {b});
  has("field", {b});
  has("item", {a, b});
  has("ret", {a, b});
  has("cycle", {a, b, nil});
  has("heap", {heap, nil});
  has("top", {});
  auto *table = module->getNamedGlobal("table");
  auto item = slots("item");
  assert(item.size() == 2 && is_contained(item, T(table, 0)) &&
         is_contained(item, T(table, bits / 8)));
  assert(slots("both").size() == 2);
  for (auto name : {"maybe", "bad", "many", "past", "before", "dependent", "ret"})
    assert(slots(name).empty());
}

int main() {
  check(32);
  check(64);
}
