// Stage ir: LLVM analysis managers for one pass pipeline.
#pragma once
#include <llvm/Passes/PassBuilder.h>

namespace vereda::ir {
// Proxies refer to the other managers. Keep them at stable addresses and
// destroy them in reverse declaration order, starting with module analyses.
struct PassAnalyses {
  llvm::LoopAnalysisManager loops;
  llvm::FunctionAnalysisManager functions;
  llvm::CGSCCAnalysisManager sccs;
  llvm::ModuleAnalysisManager modules;
  llvm::PassBuilder builder;

  PassAnalyses() {
    builder.registerModuleAnalyses(modules);
    builder.registerCGSCCAnalyses(sccs);
    builder.registerFunctionAnalyses(functions);
    builder.registerLoopAnalyses(loops);
    builder.crossRegisterProxies(loops, functions, sccs, modules);
  }
  PassAnalyses(const PassAnalyses &) = delete;
  PassAnalyses &operator=(const PassAnalyses &) = delete;
};
} // namespace vereda::ir
