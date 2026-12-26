// Stage ir: classify synchronization spellings independently of call admission.
#pragma once
#include <llvm/ADT/StringRef.h>

namespace vereda::ir {

// Names alone never establish library semantics, argument types or effects.
// C11 adapters have a different ABI and run their linked bodies first.
enum class SyncOp {
  None, Create, Join, Detach, Self, Exit, Once, MutexInit, MutexLock, MutexUnlock,
  MutexTrylock, MutexDestroy, AttrInit, AttrSettype, AttrGettype, AttrDestroy, CondInit,
  CondSignal, CondBroadcast, CondDestroy, CondWait, CondTimedwait, BarrierInit, BarrierWait,
  BarrierDestroy, RWRdlock, RWWrlock, RWUnlock, ThreadAttrInit, ThreadAttrDestroy,
  ThreadAttrSetdetachstate, ThreadAttrSetscope, ThreadAttrSetinheritsched,
  ThreadAttrGetstacksize, ThreadAttrSetstacksize, KeyCreate, KeyDelete, Getspecific,
  Setspecific, AtomicBegin, AtomicEnd, CondCheck, CondResume, CondTimeout, ModelMutexInit,
  C11Mutex, C11Cond,
};

SyncOp syncOp(llvm::StringRef name);

inline bool mutexOp(SyncOp op) {
  return op == SyncOp::MutexInit || op == SyncOp::MutexLock || op == SyncOp::MutexUnlock ||
         op == SyncOp::MutexTrylock || op == SyncOp::MutexDestroy;
}
inline bool mutexAttrOp(SyncOp op) {
  return op == SyncOp::AttrInit || op == SyncOp::AttrSettype || op == SyncOp::AttrGettype ||
         op == SyncOp::AttrDestroy;
}
inline bool condLifecycle(SyncOp op) {
  return op == SyncOp::CondInit || op == SyncOp::CondDestroy ||
         op == SyncOp::CondSignal || op == SyncOp::CondBroadcast;
}
inline bool condWait(SyncOp op) {
  return op == SyncOp::CondWait || op == SyncOp::CondTimedwait;
}
inline bool condModel(SyncOp op) {
  return op == SyncOp::CondCheck || op == SyncOp::CondResume || op == SyncOp::CondTimeout;
}
inline bool barrierOp(SyncOp op) {
  return op == SyncOp::BarrierInit || op == SyncOp::BarrierWait || op == SyncOp::BarrierDestroy;
}
inline bool atomicMarker(SyncOp op) {
  return op == SyncOp::AtomicBegin || op == SyncOp::AtomicEnd;
}
inline bool pthreadOp(SyncOp op) {
  return op >= SyncOp::Create && op <= SyncOp::Setspecific;
}

} // namespace vereda::ir
