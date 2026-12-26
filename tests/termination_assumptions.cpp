// Assumption proofs use a private copy and cannot erase original refusals.
#undef NDEBUG
#include "analysis/termination.h"
#include <cassert>
#include <llvm/AsmParser/Parser.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/Instructions.h>
#include <llvm/Support/SourceMgr.h>
#include <llvm/Support/raw_ostream.h>
#include <string>

static void check(llvm::StringRef ir, bool proven, bool unseen = false) {
  static unsigned index = 0;
  ++index;
  llvm::LLVMContext ctx;
  llvm::SMDiagnostic error;
  auto module = llvm::parseAssemblyString(ir, error, ctx);
  assert(module);
  std::string before, after;
  llvm::raw_string_ostream a(before), b(after);
  module->print(a, nullptr);
  auto result = vereda::analysis::termination(*module->getFunction("main"));
  module->print(b, nullptr);
  assert(before == after);
  if (result.unbounded.empty() != proven)
    llvm::errs() << "case " << index << ": " << result.unbounded << "\n";
  assert(result.unbounded.empty() == proven);
  assert((result.unseen.empty() && result.callback.empty()) == !unseen);
}

int main() {
  // The callback has no LLVM uses. Its assembler name is constructed
  // from an immediate and need not be the spelling of the IR symbol.
  for (bool moduleAsm : {false, true}) {
    llvm::LLVMContext ctx;
    llvm::SMDiagnostic error;
    std::string text = moduleAsm ? "module asm \".quad cb42\"\n" : "";
    text += R"(
      declare void @opaque()
      define void @"\01cb42"() { ret void }
      define void @main() {
        call void @opaque()
        ret void
      }
    )";
    if (!moduleAsm)
      text += R"(
        define void @publish() {
          call void asm sideeffect "mov cb${0:c}@GOTPCREL(%rip), %rdi", "i"(i32 42)
          ret void
        }
      )";
    auto module = llvm::parseAssemblyString(text, error, ctx);
    assert(module);
    auto result = vereda::analysis::termination(*module->getFunction("main"));
    assert(!result.callback.empty());
  }

  // Disjointness must hold for every index, including pointer-index wrap.
  // Stride 12 with residue 4 can wrap to zero; stride 16 with residue 8
  // cannot. Reads need the same audit as writes: an unpromoted read must
  // continue to observe every store to a promoted cell.
  for (unsigned bits : {32u, 64u}) {
    for (unsigned stride : {3u, 4u}) {
      for (unsigned column : {0u, 2u}) {
        for (bool read : {false, true}) {
          std::string index = "i" + std::to_string(bits);
          std::string row = "[" + std::to_string(stride) + " x i32]";
          std::string ir = "target datalayout = \"e-p:" + std::to_string(bits) +
                           ":" + std::to_string(bits) + "\"\n";
          ir += "define void @main(" + index + " %index) {\n";
          ir += R"(
          entry:
            %a = alloca [32 x i32]
            %limit = getelementptr i32, ptr %a, i32 1
            store i32 0, ptr %a
            store i32 100, ptr %limit
            br label %loop
          loop:
            %counter = load i32, ptr %a
            %n = load i32, ptr %limit
            %more = icmp ne i32 %counter, %n
            br i1 %more, label %body, label %exit
          body:
            %next = add i32 %counter, 2
            store i32 %next, ptr %a
          )";
          ir += "%variable = getelementptr " + row + ", ptr %a, " + index +
                " %index, i32 " + std::to_string(column) + "\n";
          ir += read ? "%read = load i32, ptr %variable\n"
                     : "store i32 0, ptr %variable\n";
          ir += "br label %loop\nexit:\nret void\n}";
          check(ir, stride == 4 && column == 2);
        }
      }
    }
  }
  // A bounded entry value identifies a stable cell. Equal known bits
  // alone must not merge two different indices. Even a read can alias.
  for (unsigned bits : {32u, 64u}) {
    auto indexed = [&](unsigned mask, bool independent, unsigned column, bool read) {
      std::string ir = "target datalayout = \"e-p:" + std::to_string(bits) +
                       ":" + std::to_string(bits) + "\"\n";
      ir += R"(
        define void @main(i32 %x, i32 %y) {
        entry:
          %a = alloca [8 x i32]
          %i = and i32 %x, )" + std::to_string(mask) + R"(
          %j = and i32 %y, 6
          %init = getelementptr i32, ptr %a, i32 %i
          store i32 0, ptr %init
          br label %loop
        loop:
          %ptr = getelementptr i32, ptr %a, i32 )" + (independent ? "%j" : "%i") + R"(
          %counter = load i32, ptr %ptr
          %more = icmp ne i32 %counter, 100
          br i1 %more, label %body, label %exit
        body:
          %next = add i32 %counter, 2
          store i32 %next, ptr %ptr
          %other = getelementptr i32, ptr %a, i32 )" + std::to_string(column) + "\n";
      ir += read ? "%read = load i32, ptr %other\n" : "store i32 0, ptr %other\n";
      ir += "br label %loop\nexit:\nret void\n}";
      check(ir, mask == 6 && !independent && column == 1);
    };
    for (bool read : {false, true}) {
      indexed(6, false, 1, read);
      indexed(6, false, 0, read);
      indexed(6, true, 1, read);
      indexed(14, false, 1, read);
    }
  }
  // There is no argument rank to try: in particular the direction/index
  // iteration must not evaluate an argument-index remainder with divisor 0.
  check(R"(
    define i32 @main() {
      %x = call i32 @main()
      ret i32 %x
    })", false);
  // Undef stored anew on every iteration is not an invariant bound, even
  // when mem2reg could collapse its memory phi to one undef constant.
  check(R"(
    define void @main() {
    entry:
      %cell = alloca i32
      store i32 undef, ptr %cell
      br label %loop
    loop:
      %i = phi i32 [0, %entry], [%next, %body]
      %n = load i32, ptr %cell
      %more = icmp ne i32 %i, %n
      br i1 %more, label %body, label %exit
    body:
      %next = add i32 %i, 1
      store i32 undef, ptr %cell
      br label %loop
    exit:
      ret void
    })", false);
  // A private-cell proof must not unlock an undef count in another callee.
  check(R"(
    define void @counter() {
    entry:
      %cell = alloca i32
      store i32 100, ptr %cell
      br label %loop
    loop:
      %n = load i32, ptr %cell
      %more = icmp sgt i32 %n, 0
      br i1 %more, label %body, label %exit
    body:
      %next = sub i32 %n, 1
      store i32 %next, ptr %cell
      br label %loop
    exit:
      ret void
    }
    define void @arbitrary() {
    entry:
      br label %loop
    loop:
      %i = phi i32 [0, %entry], [%next, %loop]
      %next = add i32 %i, 1
      %more = icmp ne i32 %i, undef
      br i1 %more, label %loop, label %exit
    exit:
      ret void
    }
    define void @main() {
      call void @counter()
      call void @arbitrary()
      ret void
    })", false);
  // Distinct GEPs naming the counter must share a register. An extra
  // write can reset it, even via a different or partially overlapping
  // address. The original module must survive both outcomes unchanged.
  auto fixedCells = [](const std::string &extra, bool proven) {
    check(R"(
      target datalayout = "e-p:64:64"
      define void @main(i1 %choose) {
      entry:
        %a = alloca [2 x i32]
        %counter = getelementptr [2 x i32], ptr %a, i64 0, i64 1
        store i32 100, ptr %a
        store i32 0, ptr %counter
        br label %loop
      loop:
        %n = load i32, ptr %a
        %i = load i32, ptr %counter
        %more = icmp ne i32 %i, %n
        br i1 %more, label %body, label %exit
      body:
        %next = add i32 %i, 2
        %out = getelementptr i8, ptr %a, i64 4
        store i32 %next, ptr %out
    )" + extra + R"(
        br label %loop
      exit:
        ret void
      })", proven);
  };
  fixedCells("", true);
  fixedCells(R"(
    %index = select i1 %choose, i64 0, i64 1
    %alias = getelementptr i32, ptr %a, i64 %index
    store i32 0, ptr %alias
  )", false);
  fixedCells(R"(
    %partial = getelementptr i8, ptr %a, i64 3
    store i32 0, ptr %partial, align 1
  )", false);
  fixedCells(R"(
    %again = getelementptr i32, ptr %a, i64 1
    store i32 0, ptr %again
  )", false);
  // The raw memory route consumes only this exact one-bit Boolean algebra,
  // including commuted operands, without optimizing the function body.
  for (bool commuteAnd : {false, true})
    for (bool commuteXor : {false, true}) {
      std::string a = commuteAnd ? "1, %n" : "%n, 1";
      std::string x = commuteXor ? "1, %mask" : "%mask, 1";
      check("declare void @__VERIFIER_assume(i32)\n"
            "define void @main(i32 %n) {\n"
            "%cell = alloca i32\n%mask = and i32 " + a + "\n"
            "%arg = xor i32 " + x + "\n"
            "call void @__VERIFIER_assume(i32 %arg)\nbr label %loop\n"
            "loop: %i = phi i32 [0, %0], [%next, %body]\n"
            "%done = icmp eq i32 %i, %n\n"
            "br i1 %done, label %exit, label %body\n"
            "body: store volatile i32 %i, ptr %cell\n"
            "%next = add i32 %i, 2\nbr label %loop\n"
            "exit: ret void\n}", true);
    }
  check(R"(
    declare void @__VERIFIER_assume(i32)
    declare void @llvm.assume(i1)
    define void @main() {
      call void @llvm.assume(i1 false), !vereda.verifier.assume !0
      call void @__VERIFIER_assume(i32 0)
      ret void
    }
    !0 = distinct !{})",
        false);
  check(R"(
    declare void @__VERIFIER_assume(i32)
    define void @main() {
      call void @__VERIFIER_assume(i32 0)
      call void @main()
      ret void
    })",
        false);
  check(R"(
    declare void @__VERIFIER_assume(i32)
    declare void @unknown(ptr)
    define void @callback() { ret void }
    define void @main() {
      call void @unknown(ptr @callback)
      call void @__VERIFIER_assume(i32 0)
      ret void
    })",
        false, true);
  check(R"(
    declare void @__VERIFIER_assume(i32)
    define void @main() {
      call void @__VERIFIER_assume(i32 0) ["deopt"(i32 7)]
      ret void
    })", true);
  check(R"(
    declare void @__VERIFIER_assume(i64)
    define void @main() {
      call void @__VERIFIER_assume(i64 0)
      ret void
    })", true);
  check(R"(
    declare void @__VERIFIER_assume(i32)
    define void @main(ptr %callee) {
      call void %callee(i32 0)
      call void @__VERIFIER_assume(i32 0)
      ret void
    })",
        false, true);
  // Only an integer nondeterministic result permits optimization of the
  // proof copy. A void call with the same prefix cannot be trusted.
  for (llvm::StringRef type : {"", "i32", "void"}) {
    std::string decl, call;
    if (!type.empty()) {
      std::string nondet = type.str() + " @__VERIFIER_nondet_test()";
      decl = "declare " + nondet;
      call = "call " + nondet;
    }
    check(decl + R"(
      declare void @__VERIFIER_assume(i32)
      define void @main(i32 %n) {
      entry:
        )" + call + R"(
        %even = and i32 %n, 1
        %ok = icmp eq i32 %even, 0
        %arg = zext i1 %ok to i32
        call void @__VERIFIER_assume(i32 %arg)
        br label %loop
      loop:
        %i = phi i32 [0, %entry], [%next, %body]
        %done = icmp eq i32 %i, %n
        br i1 %done, label %exit, label %body
      body:
        %next = add i32 %i, 2
        br label %loop
      exit:
        ret void
      })", type != "void");
  }
  check(R"(
    declare void @__VERIFIER_assume(i32)
    define void @main(i32 %n) {
    entry:
      %small = icmp ule i32 %n, 100
      %arg = zext i1 %small to i32
      call void @__VERIFIER_assume(i32 %arg)
      %odd = and i32 %n, 1
      %c = icmp ne i32 %odd, 0
      br i1 %c, label %bad, label %pre
    bad:
      store i32 0, ptr null
      br label %pre
    pre:
      br label %loop
    loop:
      %i = phi i32 [0, %pre], [%next, %loop]
      %next = add i32 %i, 2
      %more = icmp ne i32 %next, %n
      br i1 %more, label %loop, label %exit
    exit:
      ret void
    })", false);
  for (llvm::StringRef value : {"poison", "undef"}) {
    std::string ir = R"(
      declare void @__VERIFIER_assume(i32)
      define void @main(i32 %n) {
      entry:
        call void @__VERIFIER_assume(i32 )" + value.str() + R"()
        br label %loop
      loop:
        %i = phi i32 [0, %entry], [%next, %loop]
        %next = add i32 %i, 2
        %more = icmp ne i32 %next, %n
        br i1 %more, label %loop, label %exit
      exit:
        ret void
      })";
    check(ir, false);
  }
  check(R"(
    declare void @__VERIFIER_assume(i32)
    define void @main(i32 %n) {
    entry:
      %bad = shl i32 1, 32
      call void @__VERIFIER_assume(i32 %bad)
      br label %loop
    loop:
      %i = phi i32 [0, %entry], [%next, %loop]
      %next = add i32 %i, 2
      %more = icmp ne i32 %next, %n
      br i1 %more, label %loop, label %exit
    exit:
      ret void
    })", false);

  check(R"(
    declare void @llvm.assume(i1) noreturn
    declare void @__VERIFIER_assume(i32)
    define void @main(i32 %n) {
    entry:
      %small = icmp ule i32 %n, 100
      %arg = zext i1 %small to i32
      call void @__VERIFIER_assume(i32 %arg)
      br label %loop
    loop:
      %i = phi i32 [0, %entry], [%next, %loop]
      %next = add i32 %i, 2
      %more = icmp ne i32 %next, %n
      br i1 %more, label %loop, label %exit
    exit:
      ret void
    })", false);
}
