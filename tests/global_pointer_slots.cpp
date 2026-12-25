// Global slot offsets, caller storage and conservative fallbacks.
#undef NDEBUG
#include "analysis/global_pointer_slots.h"
#include <cassert>
#include <llvm/ADT/STLExtras.h>
#include <llvm/AsmParser/Parser.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/Operator.h>
#include <llvm/IR/ValueSymbolTable.h>
#include <llvm/IR/Verifier.h>
#include <llvm/Support/SourceMgr.h>

using namespace llvm;
using vereda::analysis::globalPointerSlots;

static void checkIndices(unsigned bits) {
  LLVMContext context;
  SMDiagnostic error;
  auto module = parseAssemblyString(R"(
    define ptr @offset(ptr %p, i32 %i) {
      %idx = sub i32 8, %i
      %addr = getelementptr i8, ptr %p, i32 %idx
      ret ptr %addr
    }
    define void @test(ptr %p, i32 %x, i1 %cond, i6 %n, i128 %wide) {
      %call = call ptr @offset(ptr %p, i32 3)
      %pick = select i1 %cond, i8 127, i8 2
      %inc = add i8 %pick, 1
      %signed = sext i8 %inc to i32
      %negative = getelementptr i8, ptr %p, i32 %signed
      %positive = zext i32 %signed to i64
      %zero = getelementptr i8, ptr %p, i64 %positive
      %top = lshr i32 %x, 30
      %stride = mul i32 %top, 3
      %scaled = getelementptr i16, ptr %p, i32 %stride
      %unknown = select i1 %cond, i32 2, i32 %x
      %partial = getelementptr inbounds i8, ptr %p, i32 %unknown
      %poisonous = select i1 %cond, i32 poison, i32 2
      %bad = getelementptr i8, ptr %p, i32 %poisonous
      %limited = zext i6 %n to i32
      %exact = getelementptr i8, ptr %p, i32 %limited
      %more = select i1 %cond, i32 %limited, i32 64
      %tooMany = getelementptr i8, ptr %p, i32 %more
      %high = lshr i128 %wide, 127
      %bit = getelementptr i8, ptr %p, i128 %high
      %rem = urem i128 %wide, 18446744073709551618
      %huge = getelementptr i8, ptr %p, i128 %rem
      %s1 = select i1 %cond, i32 %top, i32 %top
      %s2 = select i1 %cond, i32 %s1, i32 %s1
      %s3 = select i1 %cond, i32 %s2, i32 %s2
      %s4 = select i1 %cond, i32 %s3, i32 %s3
      %s5 = select i1 %cond, i32 %s4, i32 %s4
      %s6 = select i1 %cond, i32 %s5, i32 %s5
      %shared = getelementptr i8, ptr %p, i32 %s6
      %product = getelementptr [4 x i8], ptr %p, i32 %limited, i32 %top
      %three = urem i32 %x, 3
      %flipped = xor i32 %three, 5
      %eight = select i1 %cond, i32 0, i32 8
      %joined = or i32 %flipped, %eight
      %odd = getelementptr i8, ptr %p, i32 %joined
      %far = select i1 %cond, i32 1, i32 32
      %shifted = shl i32 5, %far
      %overshift = getelementptr i8, ptr %p, i32 %shifted
      %quotient = sdiv i32 -1000, %three
      %divZero = getelementptr i8, ptr %p, i32 %quotient
      br label %loop
    loop:
      %count = phi i32 [ 0, %0 ], [ %next, %loop ]
      %ring = phi i32 [ 0, %0 ], [ %turn, %loop ]
      %cycle = getelementptr i8, ptr %p, i32 %count
      %next = add i32 %count, 1
      %cell = getelementptr i8, ptr %p, i32 %ring
      %following = add i32 %ring, 1
      %turn = urem i32 %following, 3
      %after = add i32 %turn, 1
      br i1 %cond, label %loop, label %end
    end:
      ret void
    }
  )",
                                    error, context);
  assert(module);
  module->setDataLayout(bits == 32 ? "e-p:32:32" : "e-p:64:64");
  assert(!verifyModule(*module, &errs()));
  auto *vars = module->getFunction("test")->getValueSymbolTable();
  auto offsets = [&](StringRef name) {
    vereda::analysis::IndexValues indices(64);
    return vereda::analysis::pointerOffsets(*cast<GEPOperator>(vars->lookup(name)),
                                            module->getDataLayout(), indices);
  };
  auto negative = offsets("negative");
  assert(negative.size() == 2 && is_contained(negative, APInt(bits, -128, true).getZExtValue()) &&
         is_contained(negative, 3));
  auto zero = offsets("zero");
  assert(zero.size() == 2 && is_contained(zero, 0xffffff80U) && is_contained(zero, 3));
  auto scaled = offsets("scaled");
  assert(scaled.size() == 4);
  for (unsigned i : {0, 6, 12, 18})
    assert(is_contained(scaled, i));
  assert(offsets("exact").size() == 64);
  auto bit = offsets("bit");
  assert(bit.size() == 2 && is_contained(bit, 0) && is_contained(bit, 1));
  // Every select has two paths to %top, but each value is visited once.
  assert(offsets("shared").size() == 4);
  auto odd = offsets("odd");
  assert(odd.size() == 6);
  for (unsigned i : {5, 4, 7, 13, 12, 15})
    assert(is_contained(odd, i));
  // The remainder bounds the phi whatever value the cycle feeds it.
  assert(offsets("cell").size() == 3);
  // The answers on a cycle do not depend on which one is asked first.
  auto pair = [&](StringRef first, StringRef second) {
    vereda::analysis::IndexValues indices(64);
    auto ask = [&](StringRef name) { return indices.list(vars->lookup(name)).size(); };
    size_t a = ask(first), b = ask(second);
    return std::make_pair(a, b);
  };
  using Sizes = std::pair<size_t, size_t>;
  assert(pair("following", "turn") == Sizes(0, 3) && pair("turn", "following") == Sizes(3, 0));
  assert(pair("after", "turn") == Sizes(3, 3) && pair("turn", "after") == Sizes(3, 3));
  for (auto name : {"partial", "bad", "cycle", "overshift", "divZero", "tooMany", "huge", "product"})
    assert(offsets(name).empty());

  auto *call = cast<CallBase>(vars->lookup("call"));
  auto *addr = call->getCalledFunction()->getValueSymbolTable()->lookup("addr");
  auto &gep = *cast<GEPOperator>(addr);
  vereda::analysis::IndexValues anyCall(64), oneCall(64, call);
  assert(vereda::analysis::pointerOffsets(gep, module->getDataLayout(), anyCall).empty());
  auto actual = vereda::analysis::pointerOffsets(gep, module->getDataLayout(), oneCall);
  assert(actual.size() == 1 && actual.front() == 5);
}

static void check(unsigned bits) {
  vereda::analysis::SlotMerges merges;
  LLVMContext context;
  SMDiagnostic error;
  auto module = parseAssemblyString(R"(
    @large = global [128 x ptr] zeroinitializer
    @room = global [257 x ptr] zeroinitializer
    @table = global [2 x ptr] zeroinitializer
    @packed = global <{i8, ptr}> zeroinitializer, align 1

    define ptr @read(ptr %src) {
      %value = load ptr, ptr %src
      ret ptr %value
    }
    define ptr @copy(ptr byval([2 x ptr]) %src) {
      %value = load ptr, ptr %src
      ret ptr %value
    }
    define ptr @test(i32 %i, i1 %cond, ptr %unknown) {
    entry:
      %direct = call ptr @read(ptr @table)
      %copied = call ptr @copy(ptr byval([2 x ptr]) @table)
      %beforeTable = getelementptr i8, ptr @table, i32 -1
      %first = getelementptr i8, ptr %beforeTable, i32 1
      %wrapped = load ptr, ptr %first
      %byte = getelementptr i8, ptr @packed, i32 1
      %unaligned = load ptr, ptr %byte, align 1
      %masked = and i32 %i, 1
      %idx = zext i32 %masked to i64
      %addr = getelementptr ptr, ptr @table, i64 %idx
      %item = load ptr, ptr %addr
      %pick = select i1 %cond, ptr %byte, ptr @table
      %both = load ptr, ptr %pick, align 1
      %mixed = select i1 %cond, ptr %addr, ptr %unknown
      %maybe = load ptr, ptr %mixed
      %unbounded = getelementptr inbounds ptr, ptr @table, i32 %i
      %bad = load ptr, ptr %unbounded
      %largeIndex = and i32 %i, 127
      %big = getelementptr ptr, ptr @large, i32 %largeIndex
      %many = load ptr, ptr %big
      %oneTooMany = urem i32 %i, 129
      %partial = getelementptr ptr, ptr @large, i32 %oneTooMany
      %overrun = load ptr, ptr %partial
      %sixtyFour = and i32 %i, 63
      %p1 = getelementptr i8, ptr @large, i32 0
      %p2 = getelementptr i8, ptr %p1, i32 0
      %p3 = getelementptr i8, ptr %p2, i32 0
      %p4 = getelementptr i8, ptr %p3, i32 0
      %chain = getelementptr ptr, ptr %p3, i32 %sixtyFour
      %viaChain = load ptr, ptr %chain
      %longer = getelementptr ptr, ptr %p4, i32 %sixtyFour
      %tooMuchWork = load ptr, ptr %longer
      %endIndex = urem i32 %i, 256
      %atEnd = getelementptr ptr, ptr @room, i32 %endIndex
      %fits = load ptr, ptr %atEnd
      %overIndex = urem i32 %i, 257
      %over = getelementptr ptr, ptr @room, i32 %overIndex
      %tooBig = load ptr, ptr %over
      %wide = and i32 %i, 3
      %outside = getelementptr ptr, ptr @table, i32 %wide
      %past = load ptr, ptr %outside
      %negative = getelementptr ptr, ptr @table, i1 %cond
      %before = load ptr, ptr %negative
      %nested = load ptr, ptr %item
      br label %loop
    loop:
      %cycle = phi ptr [ @table, %entry ], [ %next, %loop ]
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
  assert(!verifyModule(*module, &errs()));
  auto *test = module->getFunction("test");
  auto var = [&](StringRef name) { return test->getValueSymbolTable()->lookup(name); };
  auto slots = [&](StringRef name) { return globalPointerSlots(merges, *cast<LoadInst>(var(name))); };
  using T = std::pair<const Value *, uint64_t>;
  auto *table = module->getNamedGlobal("table");
  auto wrapped = slots("wrapped");
  assert(wrapped.size() == 1 && wrapped.front() == T(table, 0));
  auto item = slots("item");
  assert(item.size() == 2 && is_contained(item, T(table, 0)) &&
         is_contained(item, T(table, bits / 8)));
  T packed(module->getNamedGlobal("packed"), 1);
  auto unaligned = slots("unaligned");
  assert(unaligned.size() == 1 && unaligned.front() == packed);
  auto both = slots("both");
  assert(both.size() == 2 && is_contained(both, packed) && is_contained(both, T(table, 0)));
  auto many = slots("many");
  assert(many.size() == 128);
  for (unsigned i = 0; i < 128; ++i)
    assert(many[i] == T(module->getNamedGlobal("large"), i * (bits / 8)));
  // Counting terminal globals as work would take 257 pairs here.
  assert(slots("viaChain").size() == 64);
  assert(slots("tooMuchWork").empty());
  assert(slots("fits").size() == 256);
  for (auto name : {"maybe", "bad", "overrun", "tooBig", "past", "before", "dependent", "nested"})
    assert(slots(name).empty());

  // Identical actual, but byval reads a private copy in the callee.
  auto through = [&](StringRef name) {
    const auto *call = cast<CallBase>(var(name));
    auto &load = cast<LoadInst>(call->getCalledFunction()->getEntryBlock().front());
    return globalPointerSlots(merges, load, {call});
  };
  auto direct = through("direct");
  assert(direct.size() == 1 && direct.front() == T(table, 0));
  assert(through("copied").empty());
}

static void checkPhis(unsigned bits) {
  vereda::analysis::SlotMerges merges;
  LLVMContext context;
  SMDiagnostic error;
  auto module = parseAssemblyString(R"(
    @a = global [64 x ptr] zeroinitializer
    @b = global [64 x ptr] zeroinitializer

    define ptr @read(ptr %address) {
      %value = load ptr, ptr %address
      ret ptr %value
    }
    define void @loop(i1 %cond, ptr %unknown, i32 %index) {
    entry:
      br label %header
    header:
      %fixed = phi ptr [ @a, %entry ], [ @b, %join ]
      %cycle = phi ptr [ @a, %entry ], [ %again, %join ]
      %atHeader = load ptr, ptr %fixed
      br i1 %cond, label %left, label %join
    left:
      br label %join
    join:
      %choice = phi ptr [ @a, %header ], [ @b, %left ]
      %partial = phi ptr [ @a, %header ], [ %unknown, %left ]
      %tainted = phi ptr [ @a, %header ], [ %fixed, %left ]
      %again = phi ptr [ @b, %header ], [ %cycle, %left ]
      %slot = getelementptr ptr, ptr %choice, i32 1
      %merged = load ptr, ptr %slot
      %good = call ptr @read(ptr %slot)
      %bad = call ptr @read(ptr %tainted)
      %missing = load ptr, ptr %partial
      %dependent = load ptr, ptr %tainted
      %recurrence = load ptr, ptr %again
      %masked = and i32 %index, 63
      %addr = getelementptr ptr, ptr %choice, i32 %masked
      %many = load ptr, ptr %addr
      br label %header
    }
    define ptr @irreducible(i1 %cond) {
    entry:
      br i1 %cond, label %first, label %second
    first:
      %address = phi ptr [ @a, %entry ], [ @b, %second ]
      %value = load ptr, ptr %address
      br i1 %cond, label %second, label %exit
    second:
      br label %first
    exit:
      ret ptr %value
    }
    define ptr @unreachablePred() {
    entry:
      br label %join
    dead:
      br label %join
    join:
      %address = phi ptr [ @a, %entry ], [ @b, %dead ]
      %value = load ptr, ptr %address
      ret ptr %value
    }
  )",
                                    error, context);
  assert(module);
  module->setDataLayout(bits == 32 ? "e-p:32:32" : "e-p:64:64");
  assert(!verifyModule(*module, &errs()));
  auto *loop = module->getFunction("loop");
  auto var = [&](StringRef name) { return loop->getValueSymbolTable()->lookup(name); };
  auto load = [&](StringRef function) -> const LoadInst & {
    return *cast<LoadInst>(module->getFunction(function)->getValueSymbolTable()->lookup("value"));
  };
  auto slots = globalPointerSlots(merges, *cast<LoadInst>(var("merged")));
  using T = std::pair<const Value *, uint64_t>;
  assert(slots.size() == 2 && is_contained(slots, T(module->getNamedGlobal("a"), bits / 8)) &&
         is_contained(slots, T(module->getNamedGlobal("b"), bits / 8)));
  auto *good = cast<CallBase>(var("good"));
  auto *bad = cast<CallBase>(var("bad"));
  assert(globalPointerSlots(merges, load("read"), {good}) == slots);
  assert(globalPointerSlots(merges, load("read"), {good, bad}).empty());
  auto many = globalPointerSlots(merges, *cast<LoadInst>(var("many")));
  assert(many.size() == 128);
  for (auto *g : {module->getNamedGlobal("a"), module->getNamedGlobal("b")})
    for (unsigned i = 0; i < 64; ++i)
      assert(is_contained(many, T(g, i * (bits / 8))));
  for (auto name : {"atHeader", "missing", "dependent", "recurrence"})
    assert(globalPointerSlots(merges, *cast<LoadInst>(var(name))).empty());
  for (auto name : {"irreducible", "unreachablePred"})
    assert(globalPointerSlots(merges, load(name)).empty());
}

int main() {
  checkIndices(32);
  checkIndices(64);
  checkPhis(32);
  checkPhis(64);
  check(32);
  check(64);
}
