// Field-sensitive Andersen candidates for induction.
#undef NDEBUG
#include "analysis/andersen.h"
#include "analysis/candidates.h"
#include "analysis/race.h"
#include "analysis/loop_cache.h"
#include <cassert>
#include <llvm/ADT/STLExtras.h>
#include <llvm/AsmParser/Parser.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/ValueSymbolTable.h>
#include <llvm/Support/SourceMgr.h>

using namespace llvm;
using vereda::analysis::Andersen;
using vereda::analysis::PointsTo;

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
  vereda::analysis::ModuleAnalyses analyses;
  Andersen graph(*main, &analyses);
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

static void checkPointsTo() {
  LLVMContext context;
  SMDiagnostic error;
  auto module = parseAssemblyString(R"(
    @arr = global [10 x i32] zeroinitializer
    @gptr = global ptr null
    @priv = global i32 0
    @esc = global i32 0
    declare ptr @malloc(i64)
    declare void @opaque(ptr)
    declare i32 @pthread_create(ptr, ptr, ptr, ptr)
    define ptr @worker(ptr %arg) {
      %loaded = load ptr, ptr %arg
      ret ptr %loaded
    }
    define void @main(i64 %idx) {
      %tid = alloca i64
      %h = call ptr @malloc(i64 40)
      store ptr %h, ptr @gptr
      %hload = load ptr, ptr @gptr
      %helem = getelementptr i32, ptr %hload, i64 %idx
      %gelem = getelementptr [10 x i32], ptr @arr, i64 0, i64 %idx
      %fixed = getelementptr [10 x i32], ptr @arr, i64 0, i64 2
      %p2 = getelementptr i32, ptr @priv, i64 0
      call i32 @pthread_create(ptr %tid, ptr null, ptr @worker, ptr @gptr)
      call void @opaque(ptr @esc)
      %escload = load ptr, ptr @esc
      ret void
    }
  )",
                                    error, context);
  assert(module);
  module->setDataLayout("e-p:64:64");
  auto *mainFn = module->getFunction("main");
  auto *workerFn = module->getFunction("worker");
  auto var = [](Function *f, StringRef name) {
    auto *p = f->getValueSymbolTable()->lookup(name);
    assert(p);
    return p;
  };
  workerFn->addFnAttr("no-builtins");
  vereda::analysis::ModuleAnalyses analyses;
  const auto &pt = analyses.pointsTo(*mainFn);
  assert(&pt == &analyses.pointsTo(*mainFn));
  assert(&pt != &analyses.pointsTo(*mainFn, false));
  assert(&pt != &analyses.pointsTo(*workerFn));
  assert(&analyses.scev(*mainFn, false) == &analyses.scev(*mainFn, true));
  assert(&analyses.scev(*workerFn, true) != &analyses.scev(*workerFn, false));
  assert(pt.valid());
  const Value *heap = var(mainFn, "h");
  const Value *arr = module->getNamedGlobal("arr");
  const Value *priv = module->getNamedGlobal("priv");
  const Value *esc = module->getNamedGlobal("esc");

  auto rHelem = pt.targets(var(mainFn, "helem"));
  assert(rHelem.complete && rHelem.objects.size() == 1 && rHelem.objects[0] == heap);

  auto rGelem = pt.targets(var(mainFn, "gelem"));
  assert(rGelem.complete && rGelem.objects.size() == 1 && rGelem.objects[0] == arr);

  assert(!pt.singleton(var(mainFn, "gelem")));
  assert(!pt.singleton(var(mainFn, "helem")));
  assert(!pt.singleton(var(mainFn, "h")));
  assert(!pt.singleton(var(mainFn, "escload")));
  assert(pt.singleton(var(mainFn, "fixed")) == (PointsTo::Target{arr, 8}));

  auto rWorker = pt.targets(var(workerFn, "loaded"));
  assert(rWorker.complete && rWorker.objects.size() == 1 && rWorker.objects[0] == heap);

  assert(!pt.escaped(heap) && !pt.escaped(arr) && !pt.escaped(priv));
  assert(pt.escaped(esc));
  auto rEscLoad = pt.targets(var(mainFn, "escload"));
  assert(!rEscLoad.complete);
}

// Integer accesses must invalidate even partial and unaligned pointer slots.
// The first two-byte access touches only the last byte of the first
// pointer. The second pointer is outside every access.
static void checkRanges(unsigned bits, unsigned count, unsigned step, bool read) {
  LLVMContext context;
  SMDiagnostic error;
  std::string ir = R"(
    @x = global i8 0
    @y = global i8 0
    define void @main() {
      %obj = alloca [520 x i8], align 8
      %tail = getelementptr i8, ptr %obj, i32 512
      store ptr @x, ptr %obj
      store ptr @y, ptr %tail
  )";
  for (unsigned i = 0; i < count; ++i) {
    // Swap neighboring accesses to exercise insertions bridging two runs.
    unsigned index = i % 2 ? i - 1 : i + 1 < count ? i + 1 : i;
    auto p = "%p" + std::to_string(i);
    ir += p + " = getelementptr i8, ptr %obj, i32 " +
          std::to_string(bits / 8 - 1 + index * step) + "\n";
    ir += (read ? "load i16, ptr " : "store i16 1, ptr ") + p + ", align 1\n";
  }
  ir += "%head = load ptr, ptr %obj\n%last = load ptr, ptr %tail\nret void\n}\n";
  auto module = parseAssemblyString(ir, error, context);
  assert(module);
  module->setDataLayout(bits == 32 ? "e-p:32:32" : "e-p:64:64");
  auto *entry = module->getFunction("main");
  PointsTo pt(*entry);
  assert(pt.valid());
  auto *vars = entry->getValueSymbolTable();
  bool precise = step <= 2 || count <= 64;
  if (read) {
    assert(pt.escaped(module->getNamedGlobal("x")));
    assert(pt.escaped(module->getNamedGlobal("y")) == !precise);
  } else {
    assert(!pt.targets(vars->lookup("head")).complete);
    auto tail = pt.targets(vars->lookup("last"));
    assert(tail.complete == precise);
    assert(is_contained(tail.objects, module->getNamedGlobal("y")));
  }
}

static void checkBytes(unsigned bits) {
  for (unsigned count : {63, 64, 65})
    for (unsigned step : {1, 2, 3})
      for (bool read : {false, true})
        checkRanges(bits, count, step, read);

  LLVMContext context;
  SMDiagnostic error;
  auto module = parseAssemblyString(R"(
    @x = global i32 0
    @src = global ptr @x
    @dst = global ptr null
    @atomic = global ptr @x
    @cas = global ptr @x
    @copied = global ptr null
    @sorted = global ptr @x
    @callbackslot = global ptr null
    define void @callback(ptr %arg) {
      store ptr @x, ptr @callbackslot
      ret void
    }
    define ptr @memcpy(ptr %dst, ptr %src, i64 %n) !vereda.linked.model !0 {
      ret ptr %dst
    }
    define void @qsort(ptr %base, ptr %callback) !vereda.linked.model !0 {
      ret void
    }
    !0 = !{}
    define void @main() {
      %byte = load i8, ptr @src
      %again = load i8, ptr @src
      %offset = getelementptr i8, ptr @dst, i32 1
      store i8 %byte, ptr %offset
      store i8 %again, ptr %offset
      %loaded = load ptr, ptr @dst
      %old = atomicrmw xchg ptr @atomic, i32 0 seq_cst
      %atomicload = load ptr, ptr @atomic
      %pair = cmpxchg ptr @cas, i32 0, i32 1 seq_cst seq_cst
      %casload = load ptr, ptr @cas
      %copy = call ptr @memcpy(ptr @copied, ptr @src, i64 1)
      %copyload = load ptr, ptr @copied
      call void @qsort(ptr @sorted, ptr @callback)
      %sortload = load ptr, ptr @sorted
      ret void
    }
  )", error, context);
  assert(module);
  module->setDataLayout(bits == 32 ? "e-p:32:32" : "e-p:64:64");
  auto *entry = module->getFunction("main");
  PointsTo pt(*entry);
  assert(pt.valid());
  for (StringRef name : {"loaded", "atomicload", "casload", "copyload", "sortload"})
    assert(!pt.targets(entry->getValueSymbolTable()->lookup(name)).complete);
  assert(pt.escaped(module->getNamedGlobal("x")));
  auto stored = pt.stored(module->getNamedGlobal("callbackslot"));
  assert(is_contained(stored.objects, module->getNamedGlobal("x")));
}

// Many overlapping copies cross several bitmap words and outgrow the hint
// budget. A full object set must still reach loads, until the graph exhausts.
static void checkObjectLimit(unsigned count, unsigned copies = 0) {
  LLVMContext context;
  SMDiagnostic error;
  std::string ir = "@slot = global ptr null\n@other = global ptr @g0\n";
  for (unsigned i = 0; i < count; ++i)
    ir += "@g" + std::to_string(i) + " = global i8 0\n";
  ir += "define void @main() {\n";
  for (unsigned i = 0; i < count; ++i)
    ir += "store ptr @g" + std::to_string(i) + ", ptr @slot\n";
  ir += "%read = load ptr, ptr @slot\n%one = load ptr, ptr @other\n";
  for (unsigned i = 0; i < copies; ++i)
    ir += "%copy" + std::to_string(i) + " = load ptr, ptr @slot\n";
  ir += "ret void\n}\n";
  auto module = parseAssemblyString(ir, error, context);
  assert(module);
  module->setDataLayout("e-p:64:64");
  auto *entry = module->getFunction("main");
  auto *read = entry->getValueSymbolTable()->lookup("read");
  auto *slot = module->getNamedGlobal("slot");
  PointsTo pt(*entry);
  assert(!pt.singleton(read));
  if (copies) {
    assert(pt.hints(read).empty());
    assert(!pt.valid());
    assert(!pt.targets(read).complete && pt.targets(read).objects.empty());
    assert(!pt.stored(slot).complete && pt.escaped(slot));
    return;
  }
  auto *one = entry->getValueSymbolTable()->lookup("one");
  assert(pt.singleton(one) == PointsTo::Target(module->getNamedGlobal("g0"), 0));
  auto stored = pt.stored(slot);
  assert(stored.complete && stored.objects.size() == count);
  auto result = pt.targets(read);
  assert(pt.valid() && result.complete && result.objects.size() == count);
  for (unsigned i = 0; i < count; ++i)
    assert(is_contained(result.objects, module->getNamedGlobal("g" + std::to_string(i))));
}

// A wide target set must neither suppress an independent proof nor lose
// the last alias that would make that proof unsound.
static void checkWideRace() {
  LLVMContext context;
  SMDiagnostic error;
  std::string ir = R"(
    @other = global i8 0
    @slot = global ptr null
    declare i32 @pthread_create(ptr, ptr, ptr, ptr)
    define ptr @worker(ptr %arg) {
      %p = load ptr, ptr @slot
      store i8 1, ptr %p
      ret ptr null
    }
  )";
  for (unsigned i = 0; i < 513; ++i)
    ir += "@g" + std::to_string(i) + " = global i8 0\n";
  ir += "define void @main() {\n";
  for (unsigned i = 0; i < 513; ++i)
    ir += "store ptr @g" + std::to_string(i) + ", ptr @slot\n";
  ir += R"(
    %tid = alloca i64
    call i32 @pthread_create(ptr %tid, ptr null, ptr @worker, ptr null)
    store i8 2, ptr @other
    ret void
  })";
  auto module = parseAssemblyString(ir, error, context);
  assert(module);
  module->setDataLayout("e-p:64:64");
  auto *entry = module->getFunction("main");
  assert(vereda::analysis::provesRaceFreedom(*entry));
  auto *write = cast<StoreInst>(entry->getEntryBlock().getTerminator()->getPrevNode());
  write->setOperand(1, module->getNamedGlobal("g512"));
  assert(!vereda::analysis::provesRaceFreedom(*entry));
}

// A ptrtoint folded into another instruction's operand exposes its object, as
// one that is an instruction does.
static void checkConstantInteger() {
  LLVMContext context;
  SMDiagnostic error;
  auto module = parseAssemblyString(R"(
    @stored = internal global i32 0
    @added = internal global i32 0
    @unused = internal global i32 0
    define void @main(i64 %i) {
      %slot = alloca i64
      store i64 ptrtoint (ptr @stored to i64), ptr %slot
      %sum = add i64 %i, ptrtoint (ptr @added to i64)
      store i64 %sum, ptr %slot
      store i32 1, ptr @unused
      ret void
    }
  )",
                                    error, context);
  assert(module);
  PointsTo pt(*module->getFunction("main"));
  assert(pt.valid());
  assert(pt.escaped(module->getNamedGlobal("stored")));
  assert(pt.escaped(module->getNamedGlobal("added")));
  assert(!pt.escaped(module->getNamedGlobal("unused")));
}

// A constant address where memory puts no object exposes nothing by itself,
// but it is an unknown pointer: what is read or written there leaves the
// graph. Any other constant, and every computed integer, may reach what the
// program stored.
static void checkConstantAddress(unsigned bits, const std::string &integer, bool noObject,
                                 const std::string &space = "") {
  LLVMContext context;
  SMDiagnostic error;
  std::string word = "i" + std::to_string(bits);
  std::string ir = R"(
    @kept = internal global i32 0
    @slot = internal global ptr @kept
    @handler = internal global ptr @work
    @lost = internal global i32 0
    @given = internal global i32 0
    @passed = internal global i32 0
    @moved = internal global i32 0
    declare i32 @pthread_create(ptr, ptr, ptr, ptr)
    declare void @llvm.memcpy.p0.p0.i64(ptr, ptr, i64, i1)
    define internal ptr @work(ptr %p) {
      ret ptr null
    }
    define void @main(WORD %n, i1 %c) {
      %tid = alloca i64
      %copy = alloca ptr
      %cast = inttoptr WORD INTEGER to ptrSPACE
      %inst = CONVERT ptrSPACE %cast to ptr
      store ptr @kept, ptr @slot
      store ptr %inst, ptr @handler
      %h = load ptr, ptr @handler
      %either = select i1 %c, ptr @slot, ptr %inst
      %read = load ptr, ptr %either
      ret void
    }
    define void @accesses(WORD %n, i1 %c) {
      %tid = alloca i64
      %copy = alloca ptr
      %cast = inttoptr WORD INTEGER to ptrSPACE
      %inst = CONVERT ptrSPACE %cast to ptr
      store ptr @kept, ptr @slot
      %either = select i1 %c, ptr @slot, ptr %inst
      store ptr @lost, ptr %either
      %call = select i1 %c, ptr @work, ptr %inst
      %r = call ptr %call(ptr @given)
      call i32 @pthread_create(ptr %tid, ptr null, ptr %call, ptr @passed)
      %step = getelementptr i8, ptr %inst, WORD %n
      store ptr @moved, ptr %step
      call void @llvm.memcpy.p0.p0.i64(ptr %copy, ptr %inst, i64 8, i1 false)
      ret void
    }
  )";
  auto replace = [&](const std::string &from, const std::string &to) {
    for (size_t at; (at = ir.find(from)) != std::string::npos;)
      ir.replace(at, from.size(), to);
  };
  replace("WORD", word);
  replace("INTEGER", integer);
  replace("SPACE", space);
  replace("CONVERT", space.empty() ? "bitcast" : "addrspacecast");
  auto module = parseAssemblyString(ir, error, context);
  assert(module);
  module->setDataLayout("e-p:" + std::to_string(bits) + ":" + std::to_string(bits));
  auto global = [&](const char *name) { return module->getNamedValue(name); };
  auto *main = module->getFunction("main");
  auto local = [](Function *f, const char *name) { return f->getValueSymbolTable()->lookup(name); };
  PointsTo pt(*main);
  assert(pt.valid());
  assert(pt.escaped(global("kept")) == !noObject);
  assert(!pt.targets(local(main, "inst")).complete);
  auto handler = pt.targets(local(main, "h"));
  assert(!handler.complete && is_contained(handler.objects, global("work")));
  assert(!pt.functionTargets(local(main, "h")));
  assert(!pt.exactTargets(local(main, "h")));
  assert(!pt.singleton(local(main, "either")));
  assert(!pt.targets(local(main, "read")).complete);

  auto *accesses = module->getFunction("accesses");
  PointsTo used(*accesses);
  assert(used.valid());
  assert(used.escaped(global("kept")) == !noObject);
  for (const char *name : {"lost", "given", "passed", "moved"})
    assert(used.escaped(global(name)));
  assert(!used.targets(local(accesses, "step")).complete);
  assert(!used.stored(local(accesses, "copy")).complete);
}

// What the graph does not follow must escape: a pointer that reaches
// unknown code or an unknown value may only point to escaped objects.
static void checkGaps() {
  LLVMContext context;
  SMDiagnostic error;
  auto module = parseAssemblyString(R"(
    @kept = internal global i32 0
    @result = internal global i32 0
    @joined = internal global i32 0
    @left = internal global i32 0
    @late = internal global i32 0
    @lateSlot = internal global ptr null
    @spawner = internal global ptr @spawn
    @asInt = internal global i32 0
    @retyped = internal global i32 0
    @bundled = internal global i32 0
    @intResult = internal global i32 0
    @inStruct = internal global i32 0
    @inVector = internal global i32 0
    @inConstant = internal global i32 0
    @aliased = internal global i32 0
    @alias = internal alias i32, ptr @aliased
    @swapped = internal global i32 0
    @swapSlot = internal global ptr @swapped
    declare void @opaque(ptr)
    declare void @pthread_exit(ptr)
    declare i32 @pthread_create(ptr, ptr, ptr, ptr)
    declare i32 @pthread_join(i64, ptr)
    define internal ptr @giver() {
      ret ptr @result
    }
    define internal ptr @joiner(ptr %a) {
      ret ptr @joined
    }
    define internal ptr @leaver(ptr %a) {
      call void @pthread_exit(ptr @left)
      unreachable
    }
    define internal ptr @lateWorker(ptr %a) {
      store ptr @late, ptr %a
      ret ptr null
    }
    define internal void @spawn(ptr %start) {
      %tid = alloca i64
      call i32 @pthread_create(ptr %tid, ptr null, ptr %start, ptr @lateSlot)
      ret void
    }
    define internal ptr @numbered(ptr %a) {
      store i32 1, ptr %a
      ret ptr null
    }
    define internal void @takesInt(i64 %x) {
      ret void
    }
    define internal void @takesPtr(ptr %p) {
      store i32 1, ptr %p
      ret void
    }
    define internal void @direct() {
      ret void
    }
    define internal ptr @givesInt() {
      ret ptr @intResult
    }
    define internal void @takesStruct({ ptr, i64 } %s) {
      ret void
    }
    define void @main(i64 %n) {
      %tid = alloca i64
      store i32 1, ptr @kept
      call void @opaque(ptr @giver)
      call i32 @pthread_create(ptr %tid, ptr null, ptr @joiner, ptr null)
      call i32 @pthread_create(ptr %tid, ptr null, ptr @leaver, ptr null)
      %result = alloca ptr
      call i32 @pthread_join(i64 0, ptr %result)
      %spawn = load ptr, ptr @spawner
      call void %spawn(ptr @lateWorker)
      call i32 (ptr, ptr, ptr, i64) @pthread_create(ptr %tid, ptr null, ptr @numbered, i64 %n)
      call void (ptr) @takesInt(ptr @asInt)
      %far = addrspacecast ptr @retyped to ptr addrspace(1)
      call void (ptr addrspace(1)) @takesPtr(ptr addrspace(1) %far)
      call void @direct() [ "deopt"(ptr @bundled) ]
      %word = call i64 () @givesInt()
      %struct = insertvalue { ptr, i64 } poison, ptr @inStruct, 0
      %vector = insertelement <2 x ptr> poison, ptr @inVector, i32 0
      call void @takesStruct({ ptr, i64 } { ptr @inConstant, i64 0 })
      store i32 1, ptr @alias
      %old = cmpxchg ptr @swapSlot, ptr null, ptr null seq_cst seq_cst
      ret void
    }
  )",
                                    error, context);
  assert(module);
  PointsTo pt(*module->getFunction("main"));
  assert(pt.valid());
  auto escaped = [&](const char *name) { return pt.escaped(module->getNamedGlobal(name)); };
  assert(!escaped("kept"));
  // The result of a function unknown code may call, and what a thread
  // returns or leaves with pthread_exit for a pthread_join that asks for it.
  assert(escaped("result"));
  assert(escaped("joined"));
  assert(escaped("left"));
  // A start routine already known when its pthread_create is scanned still
  // gets the argument, and one given a number has an unknown argument.
  assert(is_contained(pt.stored(module->getNamedGlobal("lateSlot")).objects,
                      module->getNamedGlobal("late")));
  assert(!pt.targets(module->getFunction("numbered")->getArg(0)).complete);
  // Arguments and results that change type between the call and the callee.
  assert(escaped("asInt"));
  assert(escaped("retyped"));
  assert(!pt.targets(module->getFunction("takesPtr")->getArg(0)).complete);
  assert(escaped("intResult"));
  assert(escaped("bundled"));
  // Pointers inside aggregates, vectors and constants no rule follows.
  assert(escaped("inStruct"));
  assert(escaped("inVector"));
  assert(escaped("inConstant"));
  assert(escaped("aliased"));
  // The old value a cmpxchg returns was read from its address.
  assert(escaped("swapped"));
}

// Wiring a call through a pointer can add targets to that same pointer
// while its targets are being read: @each, found only once its callers'
// targets are known, passes its second parameter on to its first.
static void checkCalleeGrowth() {
  LLVMContext context;
  SMDiagnostic error;
  auto module = parseAssemblyString(R"(
    @table = internal global ptr @each
    define internal void @a0(ptr %p, ptr %q) {
      ret void
    }
    define internal void @a1(ptr %p, ptr %q) {
      ret void
    }
    define internal void @a2(ptr %p, ptr %q) {
      ret void
    }
    define internal void @a3(ptr %p, ptr %q) {
      ret void
    }
    define internal void @a4(ptr %p, ptr %q) {
      ret void
    }
    define internal void @a5(ptr %p, ptr %q) {
      ret void
    }
    define internal void @a6(ptr %p, ptr %q) {
      ret void
    }
    define internal void @a7(ptr %p, ptr %q) {
      ret void
    }
    define internal void @more(ptr %p, ptr %q) {
      ret void
    }
    define internal void @each(ptr %p, ptr %q) {
      call void %p(ptr %q, ptr %q)
      ret void
    }
    define void @main() {
      %each = load ptr, ptr @table
      call void %each(ptr @each, ptr @more)
      call void %each(ptr @a0, ptr @more)
      call void %each(ptr @a1, ptr @more)
      call void %each(ptr @a2, ptr @more)
      call void %each(ptr @a3, ptr @more)
      call void %each(ptr @a4, ptr @more)
      call void %each(ptr @a5, ptr @more)
      call void %each(ptr @a6, ptr @more)
      call void %each(ptr @a7, ptr @more)
      ret void
    }
  )",
                                    error, context);
  assert(module);
  PointsTo pt(*module->getFunction("main"));
  assert(pt.valid());
  auto targets = pt.targets(module->getFunction("each")->getArg(0));
  assert(targets.complete && targets.objects.size() == 10);
}

static void checkImplicitAccesses() {
  LLVMContext context;
  SMDiagnostic error;
  auto module = parseAssemblyString(R"ir(
    module asm ".quad module_slot"
    @target = global i32 0
    @module_slot = global ptr @target
    @"\01slot42" = global ptr @target
    @private_slot = global ptr @target
    declare i64 @__VERIFIER_pointer_offset(ptr)
    declare void @__ubsan_handle_nonnull_arg(ptr)
    define void @main() {
      call void asm sideeffect "movq $$0, slot${0:c}(%rip)", "i,~{memory}"(i32 42)
      %off = call i64 @__VERIFIER_pointer_offset(ptr @private_slot)
      call void @__ubsan_handle_nonnull_arg(ptr @private_slot)
      %p = load ptr, ptr @private_slot
      %q = load ptr, ptr @"\01slot42"
      %r = load ptr, ptr @module_slot
      ret void
    }
  )ir", error, context);
  assert(module);
  auto *entry = module->getFunction("main");
  PointsTo pt(*entry);
  assert(pt.valid());
  auto *symbols = entry->getValueSymbolTable();
  assert(pt.escaped(module->getNamedGlobal("\1slot42")));
  assert(pt.escaped(module->getNamedGlobal("module_slot")));
  assert(!pt.escaped(module->getNamedGlobal("private_slot")));
  assert(pt.targets(symbols->lookup("p")).complete);
  assert(!pt.targets(symbols->lookup("q")).complete);
  assert(!pt.targets(symbols->lookup("r")).complete);
}

int main() {
  checkImplicitAccesses();
  checkCalleeGrowth();
  checkGaps();
  checkWideRace();
  checkObjectLimit(511);
  checkObjectLimit(512);
  checkObjectLimit(513);
  // More than two million distinct load/target pairs exhaust the graph.
  checkObjectLimit(1024, 2048);
  check(32);
  check(64);
  checkPointsTo();
  checkConstantInteger();
  for (unsigned bits : {32, 64}) {
    for (const char *constant : {"1", "15", "-1", "-4095"})
      checkConstantAddress(bits, constant, true);
    // A heap object may start at 16, and one may end where the last page starts.
    for (const char *constant : {"16", "4095", "4096", "-4096", "%n"})
      checkConstantAddress(bits, constant, false);
  }
  // A segment-relative address is no address in memory.
  checkConstantAddress(64, "-8", false, " addrspace(257)");
  checkBytes(32);
  checkBytes(64);
}
