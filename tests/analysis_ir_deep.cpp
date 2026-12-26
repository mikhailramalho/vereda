// Deep call chains, debug-type chains, and self-referencing unreachable
// divrem conditions do not overflow the stack or loop in analysis and ir.
#undef NDEBUG
#include "analysis/termination.h"
#include "analysis/thread_modular.h"
#include <llvm/AsmParser/Parser.h>
#include <llvm/Support/SourceMgr.h>
#include "analysis/writes.h"
#include "ir/callee.h"
#include "ir/debug.h"
#include "ir/load.h"
#include <llvm/Analysis/LoopInfo.h>
#include <llvm/IR/DIBuilder.h>
#include <llvm/IR/Dominators.h>
#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <llvm/Support/FileSystem.h>
#include <llvm/Support/raw_ostream.h>
#include <cassert>
#include <string>
#include <vector>

int main() {
  // 1. Deep call chain (100,000 functions) in termination() and loopWrites().
  {
    llvm::LLVMContext ctx;
    llvm::Module mod("deep_calls", ctx);
    mod.setDataLayout("e-p:64:64");
    auto *voidTy = llvm::Type::getVoidTy(ctx);
    auto *i32 = llvm::Type::getInt32Ty(ctx);
    auto *fnTy = llvm::FunctionType::get(voidTy, false);
    auto *g = new llvm::GlobalVariable(
        mod, i32, /*isConstant=*/false, llvm::GlobalValue::ExternalLinkage,
        llvm::ConstantInt::get(i32, 0), "g");

    constexpr unsigned Depth = 100000;
    std::vector<llvm::Function *> fns;
    fns.reserve(Depth);
    for (unsigned i = 0; i < Depth; ++i)
      fns.push_back(llvm::Function::Create(
          fnTy, llvm::Function::InternalLinkage, "f" + std::to_string(i), mod));

    for (unsigned i = 0; i + 1 < Depth; ++i) {
      auto *bb = llvm::BasicBlock::Create(ctx, "entry", fns[i]);
      llvm::IRBuilder<> b(bb);
      b.CreateCall(fns[i + 1]);
      b.CreateRetVoid();
    }
    {
      auto *bb = llvm::BasicBlock::Create(ctx, "entry", fns.back());
      llvm::IRBuilder<> b(bb);
      b.CreateStore(llvm::ConstantInt::get(i32, 1), g);
      b.CreateRetVoid();
    }

    auto *mainFn = llvm::Function::Create(
        fnTy, llvm::Function::ExternalLinkage, "main", mod);
    auto *entry = llvm::BasicBlock::Create(ctx, "entry", mainFn);
    auto *loopBB = llvm::BasicBlock::Create(ctx, "loop", mainFn);
    auto *exitBB = llvm::BasicBlock::Create(ctx, "exit", mainFn);
    {
      llvm::IRBuilder<> b(entry);
      b.CreateBr(loopBB);
      b.SetInsertPoint(loopBB);
      auto *iv = b.CreatePHI(i32, 2, "i");
      iv->addIncoming(llvm::ConstantInt::get(i32, 0), entry);
      b.CreateCall(fns[0]);
      auto *next = b.CreateAdd(iv, llvm::ConstantInt::get(i32, 1));
      iv->addIncoming(next, loopBB);
      b.CreateCondBr(b.CreateICmpULT(next, llvm::ConstantInt::get(i32, 4)), loopBB, exitBB);
      b.SetInsertPoint(exitBB);
      b.CreateRetVoid();
    }

    auto term = vereda::analysis::termination(*mainFn);
    assert(term.unbounded.empty());
    assert(term.unseen.empty());

    llvm::DominatorTree dt(*mainFn);
    llvm::LoopInfo li(dt);
    assert(!li.empty());
    auto written = vereda::analysis::loopWrites(**li.begin());
    assert(written.objects.contains(g));
    assert(written.pointerRoots.empty());

    // Also exercise the extended policy and its iterative recursion check
    // over the same deep call graph. The pointer is obtained before the loop;
    // this analysis records it for the walker's later runtime validation.
    auto *rootFn = llvm::Function::Create(
        llvm::FunctionType::get(llvm::PointerType::get(ctx, 0), false),
        llvm::Function::ExternalLinkage, "root", mod);
    llvm::IRBuilder<> before(entry->getTerminator());
    auto *root = before.CreateCall(rootFn);
    llvm::IRBuilder<> body(loopBB->getTerminator());
    body.CreateStore(llvm::ConstantInt::get(i32, 2), root);
    auto extended = vereda::analysis::loopWrites(**li.begin());
    assert(extended.objects.contains(g));
    assert(extended.pointerRoots.contains(root));
  }

  // A deep formal-forwarding chain must preserve both call-site actuals
  // without recursive C++ traversal or enumerating invocation contexts.
  {
    llvm::LLVMContext ctx;
    llvm::Module mod("deep_formals", ctx);
    mod.setDataLayout("e-p:64:64");
    auto *ptr = llvm::PointerType::get(ctx, 0);
    auto *voidTy = llvm::Type::getVoidTy(ctx);
    auto *i32 = llvm::Type::getInt32Ty(ctx);
    auto *type = llvm::FunctionType::get(voidTy, {ptr}, false);
    constexpr unsigned Depth = 100000;
    std::vector<llvm::Function *> fns;
    fns.reserve(Depth);
    for (unsigned i = 0; i < Depth; ++i)
      fns.push_back(llvm::Function::Create(
          type, llvm::Function::InternalLinkage, "forward" + std::to_string(i), mod));
    for (unsigned i = 0; i < Depth; ++i) {
      llvm::IRBuilder<> b(llvm::BasicBlock::Create(ctx, "entry", fns[i]));
      if (i + 1 < Depth)
        b.CreateCall(fns[i + 1], {fns[i]->getArg(0)});
      else
        b.CreateStore(llvm::ConstantInt::get(i32, 1), fns[i]->getArg(0));
      b.CreateRetVoid();
    }
    auto *owner = llvm::Function::Create(llvm::FunctionType::get(voidTy, {ptr, ptr}, false),
                                        llvm::Function::ExternalLinkage, "owner", mod);
    auto *entry = llvm::BasicBlock::Create(ctx, "entry", owner);
    auto *loop = llvm::BasicBlock::Create(ctx, "loop", owner);
    auto *exit = llvm::BasicBlock::Create(ctx, "exit", owner);
    llvm::IRBuilder<> b(entry);
    b.CreateBr(loop);
    b.SetInsertPoint(loop);
    auto *i = b.CreatePHI(i32, 2, "i");
    i->addIncoming(llvm::ConstantInt::get(i32, 0), entry);
    b.CreateCall(fns.front(), {owner->getArg(0)});
    b.CreateCall(fns.front(), {owner->getArg(1)});
    auto *next = b.CreateAdd(i, llvm::ConstantInt::get(i32, 1));
    i->addIncoming(next, loop);
    b.CreateCondBr(b.CreateICmpULT(next, llvm::ConstantInt::get(i32, 4)), loop, exit);
    b.SetInsertPoint(exit);
    b.CreateRetVoid();
    llvm::DominatorTree dt(*owner);
    llvm::LoopInfo li(dt);
    auto writes = vereda::analysis::loopWrites(**li.begin());
    assert(writes.usesMappedRoots && writes.objects.empty());
    assert(writes.pointerRoots.size() == 2 && writes.pointerRoots.contains(owner->getArg(0)) &&
           writes.pointerRoots.contains(owner->getArg(1)));
  }

  // 2. Deep DIDerivedType chain (20,000 pointer layers) in ir::sameType().
  //    At -O2 the compiler turns the original tail recursion into a loop, so
  //    this case only exercises stack depth in unoptimised (-O0) builds.
  {
    llvm::LLVMContext ctx;
    llvm::Module mod("deep_debug", ctx);
    llvm::DIBuilder dib(mod);
    auto *file = dib.createFile("t.c", "/");
    dib.createCompileUnit(llvm::dwarf::DW_LANG_C11, file, "test", false, "", 0);
    llvm::DIType *a = dib.createBasicType("int", 32, llvm::dwarf::DW_ATE_signed);
    llvm::DIType *b = dib.createBasicType("int", 32, llvm::dwarf::DW_ATE_signed);
    constexpr unsigned Depth = 100000;
    for (unsigned i = 0; i < Depth; ++i) {
      a = dib.createPointerType(a, 64);
      b = dib.createPointerType(b, 64);
    }
    assert(vereda::ir::sameType(a, b));
  }

  // 3. Self-referencing `and` in unreachable IR feeding an ubsantrap divrem
  //    branch must terminate cleanly in ir::load (keptDivremCondition).
  {
    llvm::SmallString<128> path;
    int fd = -1;
    auto ec = llvm::sys::fs::createTemporaryFile("vereda-divrem-cycle", "ll", fd, path);
    assert(!ec);
    {
      llvm::raw_fd_ostream os(fd, /*shouldClose=*/true);
      os << R"(target datalayout = "e-p:64:64"
declare void @llvm.ubsantrap(i8 immarg)
define i32 @main(i32 %x) {
entry:
  ret i32 %x
dead:
  %z = icmp ne i32 %x, 0
  %o = icmp ne i32 %x, -1
  %self = and i1 %self, %z
  %c = and i1 %self, %o
  br i1 %c, label %cont, label %trap
trap:
  call void @llvm.ubsantrap(i8 3)
  unreachable
cont:
  ret i32 0
}
)";
    }
    llvm::LLVMContext ctx;
    std::set<std::string> off{"integer-divide-by-zero"};
    auto loaded = vereda::ir::load(path, ctx, "", "main", true, false, false, false, false,
                                   false, "", off);
    llvm::sys::fs::remove(path);
    assert(static_cast<bool>(loaded));
  }

  // 4. Long literal spans in inline assembly must leave operand boundaries,
  //    escaped dollars and unmatched operand text intact.
  {
    llvm::LLVMContext ctx;
    llvm::Module mod("asm_text", ctx);
    llvm::IRBuilder<> b(ctx);
    auto *fn = llvm::Function::Create(llvm::FunctionType::get(b.getVoidTy(), false),
                                      llvm::Function::ExternalLinkage, "target", mod);
    b.SetInsertPoint(llvm::BasicBlock::Create(ctx, "entry", fn));
    auto *ty = llvm::FunctionType::get(b.getVoidTy(), {b.getInt32Ty(), fn->getType()}, false);
    auto expand = [&](llvm::StringRef text) {
      auto *assembly = llvm::InlineAsm::get(ty, text, "i,i", true);
      return vereda::ir::asmText(*b.CreateCall(assembly, {b.getInt32(42), fn}));
    };
    std::string span(65536, ' ');
    assert(expand(span) == span);
    assert(expand(span + "call ${1:P} ; mov $$0, $0" + span) ==
           span + "call target ; mov $$0, 42" + span);
    assert(expand("$0$1 $$$0 ${0:c} $2 ${oops} $") == "42target $$42 42 $2 ${oops} $");
    auto *call = b.CreateCall(llvm::InlineAsm::get(fn->getFunctionType(), "", "", true));
    assert(vereda::ir::registerOnlyAsm(*call));
    call->setMetadata("vereda.asm.undeclared.write", llvm::MDNode::get(ctx, {}));
    assert(!vereda::ir::asmMemory(*call));
    assert(!vereda::ir::registerOnlyAsm(*call));
    b.CreateRetVoid();
  }

  // The same potentially expandable loop must retain its call boundary
  // only when the walker can intercept the model.
  for (auto name : {"memmove", "strnlen", "formatter", "ordinary"}) {
    llvm::LLVMContext ctx;
    llvm::SMDiagnostic error;
    auto mod = llvm::parseAssemblyString(R"(
      target datalayout = "e-p:64:64"
      define i64 @loop(ptr %p, i64 %n) {
        br label %body
      body:
        %i = phi i64 [0, %0], [%next, %body]
        %next = add i64 %i, 1
        %done = icmp eq i64 %next, %n
        br i1 %done, label %exit, label %body
      exit:
        ret i64 %next
      }
      define i64 @main(i64 %n) {
        %a = alloca i8
        %r = call i64 @loop(ptr %a, i64 %n)
        ret i64 %r
      }
    )", error, ctx);
    assert(mod);
    auto *model = mod->getFunction("loop");
    model->setName(name);
    model->setMetadata(llvm::StringRef(name) == "formatter" ? "vereda.closed.formatter"
                                                            : "vereda.linked.model",
                       llvm::MDNode::get(ctx, {}));
    llvm::cantFail(vereda::ir::separateInductionCalls(*mod->getFunction("main"), false));
    assert(model->use_empty() == (llvm::StringRef(name) == "ordinary"));
  }

  {
    llvm::LLVMContext ctx;
    llvm::SMDiagnostic error;
    auto mod = llvm::parseAssemblyString(R"(
      declare i32 @pthread_create(ptr, ptr, ptr, ptr)
      declare void @__ubsan_handle_invalid_builtin_abort(ptr)
      define ptr @worker(ptr %arg) {
        call void @__ubsan_handle_invalid_builtin_abort(ptr %arg)
        unreachable
      }
      define i32 @main() {
        %id = alloca i64
        %r = call i32 @pthread_create(ptr %id, ptr null, ptr @worker, ptr null)
        ret i32 0
      }
    )", error, ctx);
    assert(mod);
    auto &entry = *mod->getFunction("main");
    assert(vereda::analysis::maySequentializeThreads(entry, false));
    mod->getFunction("__ubsan_handle_invalid_builtin_abort")->setName("unknown");
    assert(!vereda::analysis::maySequentializeThreads(entry, false));
  }

  return 0;
}
