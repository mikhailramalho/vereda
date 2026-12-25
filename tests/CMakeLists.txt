# Every *.c, *.i, *.rs or *.ll directly under a suite directory is a test, and so is
# every <suite>/<name>/main.c for tests with several files. The test's comment
# header describes it; see run.py. The suite name is the ctest label, so
# `ctest -L vereda` runs one suite.
# A test past this is skipped; see run.py.
set(REGRESS_TIMEOUT 300 CACHE STRING "Per-test timeout in seconds")
# A test past this fails, unless KNOWNBUG: a CI runner that runs out of memory
# stops answering instead of failing the job.
set(REGRESS_MEMORY_LIMIT 4096 CACHE STRING "Per-test memory limit in MB (address space)")

# The registration-only fixture has no verifier library or C++ toolchain.
if(TARGET libvereda)
  if(VEREDA_PDR)
    add_executable(vereda-pdr pdr.cpp)
    target_link_libraries(vereda-pdr PRIVATE libvereda)
    add_test(NAME vereda/pdr COMMAND vereda-pdr)
    set_tests_properties(vereda/pdr PROPERTIES LABELS vereda TIMEOUT 60)
  endif()
  add_executable(vereda-store-peel-prefix store_peel_prefix.cpp)
  target_link_libraries(vereda-store-peel-prefix PRIVATE libvereda)
  add_test(NAME vereda/store_peel_prefix COMMAND vereda-store-peel-prefix)
  set_tests_properties(vereda/store_peel_prefix PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-local-bv-folds local_bv_folds.cpp)
  target_link_libraries(vereda-local-bv-folds PRIVATE libvereda)
  add_test(NAME vereda/local_bv_folds COMMAND vereda-local-bv-folds)
  set_tests_properties(vereda/local_bv_folds PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-term-widths term_widths.cpp)
  target_link_libraries(vereda-term-widths PRIVATE libvereda)
  add_test(NAME vereda/term_widths COMMAND vereda-term-widths)
  set_tests_properties(vereda/term_widths PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-fold-growth fold_growth.cpp)
  target_link_libraries(vereda-fold-growth PRIVATE libvereda)
  add_test(NAME vereda/fold_growth COMMAND vereda-fold-growth)
  set_tests_properties(vereda/fold_growth PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-sc-clock-ranks sc_clock_ranks.cpp)
  target_link_libraries(vereda-sc-clock-ranks PRIVATE libvereda)
  add_test(NAME vereda/sc_clock_ranks COMMAND vereda-sc-clock-ranks)
  set_tests_properties(vereda/sc_clock_ranks PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-low-bits low_bits.cpp)
  target_link_libraries(vereda-low-bits PRIVATE libvereda)
  add_test(NAME vereda/low_bits COMMAND vereda-low-bits)
  set_tests_properties(vereda/low_bits PROPERTIES LABELS vereda TIMEOUT 60)
  add_test(NAME vereda/sc_outcomes
    COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/sc_outcomes.py"
            "${CMAKE_SOURCE_DIR}/vereda" $<TARGET_FILE:vereda-bin> "${LLVM_TOOLS_BINARY_DIR}/clang")
  set_tests_properties(vereda/sc_outcomes PROPERTIES LABELS vereda TIMEOUT 120)
  set(sc_native_groups 6)
  foreach(group RANGE 1 ${sc_native_groups})
    add_test(NAME vereda/sc_native_${group} COMMAND python3 -u
      "${CMAKE_CURRENT_SOURCE_DIR}/sc_native.py" "${LLVM_TOOLS_BINARY_DIR}/clang"
      --group ${group} ${sc_native_groups})
    set_tests_properties(vereda/sc_native_${group} PROPERTIES LABELS vereda TIMEOUT 240)
  endforeach()
  add_executable(vereda-source-congruences source_congruences.cpp)
  target_link_libraries(vereda-source-congruences PRIVATE libvereda)
  add_test(NAME vereda/source_congruences COMMAND vereda-source-congruences)
  set_tests_properties(vereda/source_congruences PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-guarded-finite guarded_finite.cpp)
  target_link_libraries(vereda-guarded-finite PRIVATE libvereda)
  add_test(NAME vereda/guarded_finite COMMAND vereda-guarded-finite)
  set_tests_properties(vereda/guarded_finite PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-float-miter float_miter.cpp)
  target_link_libraries(vereda-float-miter PRIVATE libvereda)
  add_test(NAME vereda/float_miter COMMAND vereda-float-miter)
  set_tests_properties(vereda/float_miter PROPERTIES LABELS vereda TIMEOUT 120)
  add_executable(vereda-count-zeros count_zeros.cpp)
  target_link_libraries(vereda-count-zeros PRIVATE libvereda)
  add_test(NAME vereda/encoder_count_zeros COMMAND vereda-count-zeros)
  set_tests_properties(vereda/encoder_count_zeros PROPERTIES LABELS vereda TIMEOUT 120)

  add_executable(vereda-fptosi-sat fptosi_sat.cpp)
  target_link_libraries(vereda-fptosi-sat PRIVATE libvereda)
  add_test(NAME vereda/fptosi_sat COMMAND vereda-fptosi-sat)
  set_tests_properties(vereda/fptosi_sat PROPERTIES LABELS vereda TIMEOUT 120)
  add_executable(vereda-memory-reuse-candidates memory_reuse_candidates.cpp)
  target_link_libraries(vereda-memory-reuse-candidates PRIVATE libvereda)
  add_test(NAME vereda/memory_reuse_candidates COMMAND vereda-memory-reuse-candidates)
  set_tests_properties(vereda/memory_reuse_candidates PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-sc-forwarding-agreement sc_forwarding_agreement.cpp)
  target_link_libraries(vereda-sc-forwarding-agreement PRIVATE libvereda)
  add_test(NAME vereda/sc_forwarding_agreement COMMAND vereda-sc-forwarding-agreement)
  set_tests_properties(vereda/sc_forwarding_agreement PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-memory-witness-reads memory_witness_reads.cpp)
  target_link_libraries(vereda-memory-witness-reads PRIVATE libvereda)
  add_test(NAME vereda/memory_witness_reads COMMAND vereda-memory-witness-reads)
  set_tests_properties(vereda/memory_witness_reads PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-memory-fresh-lifetime memory_fresh_lifetime.cpp)
  target_link_libraries(vereda-memory-fresh-lifetime PRIVATE libvereda)
  add_test(NAME vereda/memory_fresh_lifetime COMMAND vereda-memory-fresh-lifetime)
  set_tests_properties(vereda/memory_fresh_lifetime PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-memory-null-memo memory_null_memo.cpp)
  target_link_libraries(vereda-memory-null-memo PRIVATE libvereda)
  add_test(NAME vereda/memory_null_memo COMMAND vereda-memory-null-memo)
  set_tests_properties(vereda/memory_null_memo PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-memory-array-may-be memory_array_may_be.cpp)
  target_link_libraries(vereda-memory-array-may-be PRIVATE libvereda)
  add_test(NAME vereda/memory_array_may_be COMMAND vereda-memory-array-may-be)
  set_tests_properties(vereda/memory_array_may_be PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-dead-nondet-locals dead_nondet_locals.cpp)
  target_link_libraries(vereda-dead-nondet-locals PRIVATE libvereda)
  add_test(NAME vereda/dead_nondet_locals COMMAND vereda-dead-nondet-locals)
  set_tests_properties(vereda/dead_nondet_locals PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-carried-projection carried_projection.cpp)
  target_link_libraries(vereda-carried-projection PRIVATE libvereda)
  add_test(NAME vereda/carried_projection COMMAND vereda-carried-projection)
  set_tests_properties(vereda/carried_projection PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-witness-specification witness_specification.cpp)
  target_link_libraries(vereda-witness-specification PRIVATE libvereda)
  add_test(NAME vereda/witness_specification COMMAND vereda-witness-specification
    "${CMAKE_CURRENT_SOURCE_DIR}/vereda/witness_interval_safe.c")
  set_tests_properties(vereda/witness_specification PROPERTIES LABELS vereda TIMEOUT 60)
  add_test(NAME vereda/cleanup_witness
    COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/cleanup_witness.py"
            "${CMAKE_SOURCE_DIR}/vereda" $<TARGET_FILE:vereda-bin>
            "${LLVM_TOOLS_BINARY_DIR}/clang")
  set_tests_properties(vereda/cleanup_witness PROPERTIES LABELS vereda TIMEOUT 60)
  add_test(NAME vereda/data_race_witness
    COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/data_race_witness.py"
            "${CMAKE_SOURCE_DIR}/vereda" $<TARGET_FILE:vereda-bin>
            "${LLVM_TOOLS_BINARY_DIR}/clang")
  set_tests_properties(vereda/data_race_witness PROPERTIES LABELS vereda TIMEOUT 60)
  add_test(NAME vereda/no_overflow_witness
    COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/no_overflow_witness.py"
            "${CMAKE_SOURCE_DIR}/vereda" $<TARGET_FILE:vereda-bin>
            "${LLVM_TOOLS_BINARY_DIR}/clang")
  set_tests_properties(vereda/no_overflow_witness PROPERTIES LABELS vereda TIMEOUT 120)
  add_test(NAME vereda/fnptr_check_policy
           COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/fnptr_check_policy.py"
                   "${CMAKE_SOURCE_DIR}/vereda" $<TARGET_FILE:vereda-bin>
                   "${LLVM_TOOLS_BINARY_DIR}/clang")
  set_tests_properties(vereda/fnptr_check_policy PROPERTIES LABELS vereda TIMEOUT 120)
  add_executable(vereda-unsigned-widths unsigned_widths.cpp)
  target_link_libraries(vereda-unsigned-widths PRIVATE libvereda)
  add_test(NAME vereda/unsigned_widths COMMAND vereda-unsigned-widths)
  set_tests_properties(vereda/unsigned_widths PROPERTIES LABELS vereda TIMEOUT 120)
  add_test(NAME vereda/count_zeros
    COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/count_zeros.py"
            "${CMAKE_SOURCE_DIR}/vereda" $<TARGET_FILE:vereda-bin> "${LLVM_TOOLS_BINARY_DIR}/clang")
  set_tests_properties(vereda/count_zeros PROPERTIES LABELS vereda TIMEOUT 120)
  add_test(NAME vereda/progress_flush
    COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/progress_flush.py"
            "${CMAKE_SOURCE_DIR}/vereda" $<TARGET_FILE:vereda-bin> "${LLVM_TOOLS_BINARY_DIR}/clang")
  set_tests_properties(vereda/progress_flush PROPERTIES LABELS vereda TIMEOUT 120)
  add_test(NAME vereda/float_cast_overflow
    COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/float_cast_overflow.py"
            "${CMAKE_SOURCE_DIR}/vereda" $<TARGET_FILE:vereda-bin> "${LLVM_TOOLS_BINARY_DIR}/clang")
  set_tests_properties(vereda/float_cast_overflow PROPERTIES LABELS vereda TIMEOUT 120)
  add_test(NAME vereda/alignment_check
    COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/alignment_check.py"
            "${CMAKE_SOURCE_DIR}/vereda" $<TARGET_FILE:vereda-bin> "${LLVM_TOOLS_BINARY_DIR}/clang")
  set_tests_properties(vereda/alignment_check PROPERTIES LABELS vereda TIMEOUT 120)
  add_test(NAME vereda/uninit_check
    COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/uninit_check.py"
            "${CMAKE_SOURCE_DIR}/vereda" $<TARGET_FILE:vereda-bin> "${LLVM_TOOLS_BINARY_DIR}/clang")
  set_tests_properties(vereda/uninit_check PROPERTIES LABELS vereda TIMEOUT 120)
  add_test(NAME vereda/libc_assertions
    COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/libc_assertions.py"
            "${CMAKE_SOURCE_DIR}/vereda" $<TARGET_FILE:vereda-bin> "${LLVM_TOOLS_BINARY_DIR}/clang")
  set_tests_properties(vereda/libc_assertions PROPERTIES LABELS vereda TIMEOUT 60)
  add_test(NAME vereda/peak_memory
    COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/peak_memory.py"
            "${CMAKE_SOURCE_DIR}/vereda" $<TARGET_FILE:vereda-bin> "${LLVM_TOOLS_BINARY_DIR}/clang")
  set_tests_properties(vereda/peak_memory PROPERTIES LABELS vereda TIMEOUT 120)
  add_test(NAME vereda/output_readers COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/output_readers.py")
  add_test(NAME vereda/benchexec_growth
    COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/benchexec_growth.py")
  set_tests_properties(vereda/benchexec_growth PROPERTIES LABELS vereda TIMEOUT 60)
  set_tests_properties(vereda/output_readers PROPERTIES LABELS vereda)
  add_test(NAME vereda/import_reach_error
    COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/import_reach_error.py"
            "${CMAKE_SOURCE_DIR}/vereda" $<TARGET_FILE:vereda-bin> "${LLVM_TOOLS_BINARY_DIR}/clang")
  set_tests_properties(vereda/import_reach_error PROPERTIES LABELS vereda TIMEOUT 30)
  add_test(NAME vereda/model_dead_reads
    COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/model_dead_reads.py"
            "${LLVM_TOOLS_BINARY_DIR}/clang" "${LLVM_TOOLS_BINARY_DIR}/opt" "${CMAKE_SOURCE_DIR}/models"
            "${model_early_passes}" ${model_cflags})
  set_tests_properties(vereda/model_dead_reads PROPERTIES LABELS vereda TIMEOUT 120)
  add_test(NAME vereda/test_configurations COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/test_configurations.py")
  set_tests_properties(vereda/test_configurations PROPERTIES LABELS vereda TIMEOUT 30)
  add_test(NAME vereda/ci_regression COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/ci_regression.py")
  set_tests_properties(vereda/ci_regression PROPERTIES LABELS vereda TIMEOUT 60)

  add_executable(vereda-summary-frame-admission summary_frame_admission.cpp)
  target_link_libraries(vereda-summary-frame-admission PRIVATE libvereda)
  add_test(NAME vereda/summary_frame_admission COMMAND vereda-summary-frame-admission)
  set_tests_properties(vereda/summary_frame_admission PROPERTIES LABELS vereda TIMEOUT 60)
  add_test(NAME vereda/summary_sparse_witness COMMAND python3
    "${CMAKE_CURRENT_SOURCE_DIR}/summary_sparse_witness.py"
    "${CMAKE_SOURCE_DIR}/vereda" $<TARGET_FILE:vereda-bin> "${LLVM_TOOLS_BINARY_DIR}/clang")
  set_tests_properties(vereda/summary_sparse_witness PROPERTIES LABELS vereda TIMEOUT 120)
  add_executable(vereda-scalar-summary-trace scalar_summary_trace.cpp)
  target_link_libraries(vereda-scalar-summary-trace PRIVATE libvereda)
  add_test(NAME vereda/scalar_summary_trace COMMAND vereda-scalar-summary-trace)
  set_tests_properties(vereda/scalar_summary_trace PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-table-patterns table_patterns.cpp)
  target_link_libraries(vereda-table-patterns PRIVATE libvereda)
  add_test(NAME vereda/table_patterns COMMAND vereda-table-patterns)
  set_tests_properties(vereda/table_patterns PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-store-reads store_reads.cpp)
  target_link_libraries(vereda-store-reads PRIVATE libvereda)
  add_test(NAME vereda/store_reads COMMAND vereda-store-reads)
  set_tests_properties(vereda/store_reads PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-terms-folding terms_folding.cpp)
  target_link_libraries(vereda-terms-folding PRIVATE libvereda)
  add_test(NAME vereda/terms_folding COMMAND vereda-terms-folding)
  set_tests_properties(vereda/terms_folding PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-memory-stride-joins memory_stride_joins.cpp)
  target_link_libraries(vereda-memory-stride-joins PRIVATE libvereda)
  add_test(NAME vereda/memory_stride_joins COMMAND vereda-memory-stride-joins)
  set_tests_properties(vereda/memory_stride_joins PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-memory-summary-touches memory_summary_touches.cpp)
  target_link_libraries(vereda-memory-summary-touches PRIVATE libvereda)
  add_test(NAME vereda/memory_summary_touches COMMAND vereda-memory-summary-touches)
  set_tests_properties(vereda/memory_summary_touches PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-recurrent-set-isolation recurrent_set_isolation.cpp)
  target_link_libraries(vereda-recurrent-set-isolation PRIVATE libvereda)
  add_test(NAME vereda/recurrent_set_isolation COMMAND vereda-recurrent-set-isolation)
  set_tests_properties(vereda/recurrent_set_isolation PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-encoder-checkpoint-retirement encoder_checkpoint_retirement.cpp)
  target_link_libraries(vereda-encoder-checkpoint-retirement PRIVATE libvereda)
  add_test(NAME vereda/encoder_checkpoint_retirement COMMAND vereda-encoder-checkpoint-retirement)
  set_tests_properties(vereda/encoder_checkpoint_retirement PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-memory-flush memory_flush.cpp)
  target_link_libraries(vereda-memory-flush PRIVATE libvereda)
  add_test(NAME vereda/memory_flush COMMAND vereda-memory-flush)
  set_tests_properties(vereda/memory_flush PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-memory-merge-group memory_merge_group.cpp)
  target_link_libraries(vereda-memory-merge-group PRIVATE libvereda)
  add_test(NAME vereda/memory_merge_group COMMAND vereda-memory-merge-group)
  set_tests_properties(vereda/memory_merge_group PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-memory-pointer-context memory_pointer_context.cpp)
  target_link_libraries(vereda-memory-pointer-context PRIVATE libvereda)
  add_test(NAME vereda/memory_pointer_context COMMAND vereda-memory-pointer-context)
  set_tests_properties(vereda/memory_pointer_context PROPERTIES LABELS vereda TIMEOUT 60)

  add_executable(vereda-memory-provenance-candidates memory_provenance_candidates.cpp)
  target_link_libraries(vereda-memory-provenance-candidates PRIVATE libvereda)
  add_test(NAME vereda/memory_provenance_candidates COMMAND vereda-memory-provenance-candidates)
  set_tests_properties(vereda/memory_provenance_candidates PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-array-ghost-counts array_ghost_counts.cpp)
  target_link_libraries(vereda-array-ghost-counts PRIVATE libvereda)
  add_test(NAME vereda/array_ghost_counts COMMAND vereda-array-ghost-counts)
  set_tests_properties(vereda/array_ghost_counts PROPERTIES LABELS "vereda;array;invariant" TIMEOUT 60)
  add_executable(vereda-memory-havoc-provenance memory_havoc_provenance.cpp)
  target_link_libraries(vereda-memory-havoc-provenance PRIVATE libvereda)
  add_test(NAME vereda/memory_havoc_provenance COMMAND vereda-memory-havoc-provenance)
  set_tests_properties(vereda/memory_havoc_provenance PROPERTIES LABELS vereda TIMEOUT 60)

  add_executable(vereda-memory-addresses memory_addresses.cpp)
  target_link_libraries(vereda-memory-addresses PRIVATE libvereda)
  add_test(NAME vereda/memory_addresses COMMAND vereda-memory-addresses)
  add_test(NAME vereda/memory_addresses_boundaries_32 COMMAND vereda-memory-addresses 32)
  add_test(NAME vereda/memory_addresses_boundaries_64 COMMAND vereda-memory-addresses 64)
  add_test(NAME vereda/memory_addresses_buffer_32 COMMAND vereda-memory-addresses 32 buffer)
  add_test(NAME vereda/memory_addresses_buffer_64 COMMAND vereda-memory-addresses 64 buffer)
  add_test(NAME vereda/memory_addresses_separation_32 COMMAND vereda-memory-addresses 32 separation)
  add_test(NAME vereda/memory_addresses_separation_64 COMMAND vereda-memory-addresses 64 separation)
  set_tests_properties(vereda/memory_addresses_separation_32 vereda/memory_addresses_separation_64
    vereda/memory_addresses vereda/memory_addresses_boundaries_32
    vereda/memory_addresses_boundaries_64 vereda/memory_addresses_buffer_32
    vereda/memory_addresses_buffer_64 PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-nonnull-continuation nonnull_continuation.cpp)
  target_link_libraries(vereda-nonnull-continuation PRIVATE libvereda)
  add_test(NAME vereda/nonnull_continuation COMMAND vereda-nonnull-continuation)
  set_tests_properties(vereda/nonnull_continuation PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-loop-callee-writes loop_callee_writes.cpp)
  target_link_libraries(vereda-loop-callee-writes PRIVATE libvereda)
  add_test(NAME vereda/loop_callee_writes COMMAND vereda-loop-callee-writes)
  set_tests_properties(vereda/loop_callee_writes PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-kinduction-incremental kinduction_incremental.cpp)
  target_link_libraries(vereda-kinduction-incremental PRIVATE libvereda)
  add_test(NAME vereda/kinduction_incremental COMMAND vereda-kinduction-incremental)
  set_tests_properties(vereda/kinduction_incremental PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-candidate-applicability candidate_applicability.cpp)
  target_link_libraries(vereda-candidate-applicability PRIVATE libvereda)
  add_test(NAME vereda/candidate_applicability COMMAND vereda-candidate-applicability)
  set_tests_properties(vereda/candidate_applicability PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-source-invariants source_invariants.cpp)
  target_link_libraries(vereda-source-invariants PRIVATE libvereda)
  add_test(NAME vereda/source_invariants COMMAND python3
    "${CMAKE_CURRENT_SOURCE_DIR}/source_invariants.py"
    $<TARGET_FILE:vereda-source-invariants> "${CMAKE_C_COMPILER}")
  set_tests_properties(vereda/source_invariants PROPERTIES LABELS vereda TIMEOUT 60)
  add_test(NAME vereda/callee_difference_witness COMMAND python3
    "${CMAKE_CURRENT_SOURCE_DIR}/callee_difference_witness.py"
    "${CMAKE_SOURCE_DIR}/vereda" $<TARGET_FILE:vereda-bin> "${LLVM_TOOLS_BINARY_DIR}/clang")
  set_tests_properties(vereda/callee_difference_witness PROPERTIES LABELS vereda TIMEOUT 120)
  add_test(NAME vereda/exit_binding_witness
    COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/exit_binding_witness.py"
            "${CMAKE_SOURCE_DIR}/vereda" $<TARGET_FILE:vereda-bin>
            "${LLVM_TOOLS_BINARY_DIR}/clang")
  set_tests_properties(vereda/exit_binding_witness PROPERTIES LABELS vereda TIMEOUT 120)
  add_test(NAME vereda/linked_witness COMMAND python3
    "${CMAKE_CURRENT_SOURCE_DIR}/linked_witness.py"
    "${CMAKE_SOURCE_DIR}/vereda" $<TARGET_FILE:vereda-bin> "${LLVM_TOOLS_BINARY_DIR}/clang")
  set_tests_properties(vereda/linked_witness PROPERTIES LABELS vereda TIMEOUT 180)
  add_test(NAME vereda/guarded_witness COMMAND python3
    "${CMAKE_CURRENT_SOURCE_DIR}/guarded_witness.py"
    "${PROJECT_SOURCE_DIR}/vereda" $<TARGET_FILE:vereda-bin> "${CMAKE_C_COMPILER}")
  set_tests_properties(vereda/guarded_witness PROPERTIES LABELS vereda TIMEOUT 120)
  add_test(NAME vereda/merged_witness COMMAND python3
    "${CMAKE_CURRENT_SOURCE_DIR}/merged_witness.py"
    "${CMAKE_SOURCE_DIR}/vereda" $<TARGET_FILE:vereda-bin> "${LLVM_TOOLS_BINARY_DIR}/clang")
  set_tests_properties(vereda/merged_witness PROPERTIES LABELS vereda TIMEOUT 180)
  add_test(NAME vereda/pointer_witness COMMAND python3
    "${CMAKE_CURRENT_SOURCE_DIR}/pointer_witness.py"
    "${CMAKE_SOURCE_DIR}/vereda" $<TARGET_FILE:vereda-bin> "${LLVM_TOOLS_BINARY_DIR}/clang")
  set_tests_properties(vereda/pointer_witness PROPERTIES LABELS vereda TIMEOUT 180)
  add_executable(vereda-andersen andersen.cpp)
  target_link_libraries(vereda-andersen PRIVATE libvereda)
  add_test(NAME vereda/andersen COMMAND vereda-andersen)
  set_tests_properties(vereda/andersen PROPERTIES LABELS vereda TIMEOUT 60)

  add_executable(vereda-global-pointer-slots global_pointer_slots.cpp)
  target_link_libraries(vereda-global-pointer-slots PRIVATE libvereda)
  add_test(NAME vereda/global_pointer_slots COMMAND vereda-global-pointer-slots)
  set_tests_properties(vereda/global_pointer_slots PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-invariant-candidates invariant_candidates.cpp)
  target_link_libraries(vereda-invariant-candidates PRIVATE libvereda)
  add_test(NAME vereda/invariant_candidates COMMAND vereda-invariant-candidates)
  set_tests_properties(vereda/invariant_candidates PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-loop-transition loop_transition.cpp)
  target_link_libraries(vereda-loop-transition PRIVATE libvereda)
  add_test(NAME vereda/loop_transition COMMAND vereda-loop-transition)
  set_tests_properties(vereda/loop_transition PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-solver-verdicts solver_verdicts.cpp)
  target_link_libraries(vereda-solver-verdicts PRIVATE libvereda)
  add_test(NAME vereda/solver_verdicts COMMAND vereda-solver-verdicts)
  set_tests_properties(vereda/solver_verdicts PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-solver-aborts solver_aborts.cpp)
  target_link_libraries(vereda-solver-aborts PRIVATE libvereda)
  add_test(NAME vereda/solver_aborts COMMAND vereda-solver-aborts)
  set_tests_properties(vereda/solver_aborts PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-lambda-dependencies lambda_dependencies.cpp)
  target_link_libraries(vereda-lambda-dependencies PRIVATE libvereda)
  add_test(NAME vereda/lambda_dependencies COMMAND vereda-lambda-dependencies)
  set_tests_properties(vereda/lambda_dependencies PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-symbolic-remainder-ranges symbolic_remainder_ranges.cpp)
  target_link_libraries(vereda-symbolic-remainder-ranges PRIVATE libvereda)
  add_test(NAME vereda/symbolic_remainder_ranges COMMAND vereda-symbolic-remainder-ranges)
  set_tests_properties(vereda/symbolic_remainder_ranges PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-signed-ranges signed_ranges.cpp)
  target_link_libraries(vereda-signed-ranges PRIVATE libvereda)
  add_test(NAME vereda/signed_ranges COMMAND vereda-signed-ranges)
  set_tests_properties(vereda/signed_ranges PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-ite-arm-ranges ite_arm_ranges.cpp)
  target_link_libraries(vereda-ite-arm-ranges PRIVATE libvereda)
  add_test(NAME vereda/ite_arm_ranges COMMAND vereda-ite-arm-ranges)
  set_tests_properties(vereda/ite_arm_ranges PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-ite-chain-eq ite_chain_eq.cpp)
  target_link_libraries(vereda-ite-chain-eq PRIVATE libvereda)
  add_test(NAME vereda/ite_chain_eq_terms COMMAND vereda-ite-chain-eq)
  set_tests_properties(vereda/ite_chain_eq_terms PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-linear-sums linear_sums.cpp)
  target_link_libraries(vereda-linear-sums PRIVATE libvereda)
  add_test(NAME vereda/linear_sums COMMAND vereda-linear-sums)
  set_tests_properties(vereda/linear_sums PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-cellmap cellmap.cpp)
  target_link_libraries(vereda-cellmap PRIVATE libvereda)
  add_test(NAME vereda/cellmap COMMAND vereda-cellmap)
  set_tests_properties(vereda/cellmap PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-persistent-intervals persistent_intervals.cpp)
  target_link_libraries(vereda-persistent-intervals PRIVATE libvereda)
  add_test(NAME vereda/persistent_intervals COMMAND vereda-persistent-intervals)
  set_tests_properties(vereda/persistent_intervals PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-condition-literals condition_literals.cpp)
  target_link_libraries(vereda-condition-literals PRIVATE libvereda)
  add_test(NAME vereda/condition_literals COMMAND vereda-condition-literals)
  set_tests_properties(vereda/condition_literals PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-context-simplify context_simplify.cpp)
  target_link_libraries(vereda-context-simplify PRIVATE libvereda)
  add_test(NAME vereda/context_simplify COMMAND vereda-context-simplify)
  set_tests_properties(vereda/context_simplify PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-given-open-query given_open_query.cpp)
  target_link_libraries(vereda-given-open-query PRIVATE libvereda)
  add_test(NAME vereda/given_open_query COMMAND vereda-given-open-query)
  set_tests_properties(vereda/given_open_query PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-given-bounds given_bounds.cpp)
  target_link_libraries(vereda-given-bounds PRIVATE libvereda)
  add_test(NAME vereda/given_bounds COMMAND vereda-given-bounds)
  set_tests_properties(vereda/given_bounds PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-float-choice-cmp float_choice_cmp.cpp)
  target_link_libraries(vereda-float-choice-cmp PRIVATE libvereda)
  add_test(NAME vereda/float_choice_cmp COMMAND vereda-float-choice-cmp)
  set_tests_properties(vereda/float_choice_cmp PROPERTIES LABELS vereda TIMEOUT 120)
  add_executable(vereda-float-self-cmp float_self_cmp.cpp)
  target_link_libraries(vereda-float-self-cmp PRIVATE libvereda)
  add_test(NAME vereda/float_self_cmp COMMAND vereda-float-self-cmp)
  set_tests_properties(vereda/float_self_cmp PROPERTIES LABELS vereda TIMEOUT 120)
  add_executable(vereda-float-bounds float_bounds.cpp)
  target_link_libraries(vereda-float-bounds PRIVATE libvereda)
  add_test(NAME vereda/float_bounds COMMAND vereda-float-bounds)
  set_tests_properties(vereda/float_bounds PROPERTIES LABELS vereda TIMEOUT 120)
  add_test(NAME vereda/transitive_order
    COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/transitive_order.py"
            "${CMAKE_SOURCE_DIR}/vereda" $<TARGET_FILE:vereda-bin>
            "${LLVM_TOOLS_BINARY_DIR}/clang")
  set_tests_properties(vereda/transitive_order PROPERTIES LABELS vereda TIMEOUT 200)
  add_executable(vereda-unsigned-borrow-facts unsigned_borrow_facts.cpp)
  target_link_libraries(vereda-unsigned-borrow-facts PRIVATE libvereda)
  add_test(NAME vereda/unsigned_borrow_facts COMMAND vereda-unsigned-borrow-facts)
  set_tests_properties(vereda/unsigned_borrow_facts PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-float-boxes float_boxes.cpp)
  target_link_libraries(vereda-float-boxes PRIVATE libvereda)
  add_test(NAME vereda/float_boxes COMMAND vereda-float-boxes)
  set_tests_properties(vereda/float_boxes PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-boolean-facts boolean_facts.cpp)
  target_link_libraries(vereda-boolean-facts PRIVATE libvereda)
  add_test(NAME vereda/boolean_facts COMMAND vereda-boolean-facts)
  set_tests_properties(vereda/boolean_facts PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-weighted-ranking weighted_ranking.cpp)
  target_link_libraries(vereda-weighted-ranking PRIVATE libvereda)
  add_test(NAME vereda/weighted_ranking COMMAND vereda-weighted-ranking)
  set_tests_properties(vereda/weighted_ranking PROPERTIES LABELS vereda TIMEOUT 120)
  add_executable(vereda-termination-assumptions termination_assumptions.cpp)
  target_link_libraries(vereda-termination-assumptions PRIVATE libvereda)
  add_test(NAME vereda/termination_assumptions COMMAND vereda-termination-assumptions)
  set_tests_properties(vereda/termination_assumptions PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-replay-inputs replay_inputs.cpp)
  target_link_libraries(vereda-replay-inputs PRIVATE libvereda)
  add_test(NAME vereda/replay_inputs COMMAND vereda-replay-inputs)
  set_tests_properties(vereda/replay_inputs PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-state-closure state_closure.cpp)
  target_link_libraries(vereda-state-closure PRIVATE libvereda)
  add_test(NAME vereda/state_closure COMMAND vereda-state-closure)
  set_tests_properties(vereda/state_closure PROPERTIES LABELS vereda TIMEOUT 60)

  add_executable(vereda-analysis-ir-deep analysis_ir_deep.cpp)
  target_link_libraries(vereda-analysis-ir-deep PRIVATE libvereda)
  add_test(NAME vereda/analysis_ir_deep COMMAND vereda-analysis-ir-deep)
  set_tests_properties(vereda/analysis_ir_deep PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-encoder-constants encoder_constants.cpp)
  target_link_libraries(vereda-encoder-constants PRIVATE libvereda)
  add_test(NAME vereda/encoder_constants COMMAND vereda-encoder-constants)
  set_tests_properties(vereda/encoder_constants PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-trailing-zeros trailing_zeros.cpp)
  target_link_libraries(vereda-trailing-zeros PRIVATE libvereda)
  add_test(NAME vereda/trailing_zeros COMMAND vereda-trailing-zeros)
  set_tests_properties(vereda/trailing_zeros PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-constant-chains-bitwise constant_chains_bitwise.cpp)
  target_link_libraries(vereda-constant-chains-bitwise PRIVATE libvereda)
  add_test(NAME vereda/constant_chains_bitwise COMMAND vereda-constant-chains-bitwise)
  set_tests_properties(vereda/constant_chains_bitwise PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-pointwise-polynomials pointwise_polynomials.cpp)
  target_link_libraries(vereda-pointwise-polynomials PRIVATE libvereda)
  add_test(NAME vereda/pointwise_polynomials COMMAND vereda-pointwise-polynomials)
  set_tests_properties(vereda/pointwise_polynomials PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-constant-chains-shifts constant_chains_shifts.cpp)
  target_link_libraries(vereda-constant-chains-shifts PRIVATE libvereda)
  add_test(NAME vereda/constant_chains_shifts COMMAND vereda-constant-chains-shifts)
  set_tests_properties(vereda/constant_chains_shifts PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-constant-chains-division constant_chains_division.cpp)
  target_link_libraries(vereda-constant-chains-division PRIVATE libvereda)
  add_test(NAME vereda/constant_chains_division COMMAND vereda-constant-chains-division)
  set_tests_properties(vereda/constant_chains_division PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-constant-chains-powers constant_chains_powers.cpp)
  target_link_libraries(vereda-constant-chains-powers PRIVATE libvereda)
  add_test(NAME vereda/constant_chains_powers COMMAND vereda-constant-chains-powers)
  set_tests_properties(vereda/constant_chains_powers PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-commutative-sharing commutative_sharing.cpp)
  target_link_libraries(vereda-commutative-sharing PRIVATE libvereda)
  add_test(NAME vereda/commutative_sharing COMMAND vereda-commutative-sharing)
  set_tests_properties(vereda/commutative_sharing PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-difference-buckets difference_buckets.cpp)
  target_link_libraries(vereda-difference-buckets PRIVATE libvereda)
  add_test(NAME vereda/difference_buckets COMMAND vereda-difference-buckets)
  set_tests_properties(vereda/difference_buckets PROPERTIES LABELS vereda TIMEOUT 60)
  add_executable(vereda-numerical-domain numerical_domain.cpp)
  target_link_libraries(vereda-numerical-domain PRIVATE libvereda)
  add_test(NAME vereda/numerical_domain COMMAND vereda-numerical-domain)
  set_tests_properties(vereda/numerical_domain PROPERTIES LABELS vereda TIMEOUT 60)
  add_test(NAME vereda/banner
    COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/banner.py"
            "${CMAKE_SOURCE_DIR}/vereda" $<TARGET_FILE:vereda-bin> "${LLVM_TOOLS_BINARY_DIR}/clang")
  set_tests_properties(vereda/banner PROPERTIES LABELS vereda)
  add_test(NAME vereda/out_of_memory
    COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/out_of_memory.py"
            "${CMAKE_SOURCE_DIR}/vereda" $<TARGET_FILE:vereda-bin> "${LLVM_TOOLS_BINARY_DIR}/clang")
  set_tests_properties(vereda/out_of_memory PROPERTIES LABELS vereda TIMEOUT 120)
  add_test(NAME vereda/check_flags
    COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/check_flags.py"
            "${CMAKE_SOURCE_DIR}/vereda" $<TARGET_FILE:vereda-bin> "${LLVM_TOOLS_BINARY_DIR}/clang")
  set_tests_properties(vereda/check_flags PROPERTIES LABELS vereda TIMEOUT 120)
  add_test(NAME vereda/libm_fold
    COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/libm_fold.py"
            "${CMAKE_SOURCE_DIR}/vereda" $<TARGET_FILE:vereda-bin> "${LLVM_TOOLS_BINARY_DIR}/clang")
  set_tests_properties(vereda/libm_fold PROPERTIES LABELS vereda TIMEOUT 300)
  add_test(NAME vereda/model_attributes
    COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/model_attributes.py"
            "${LLVM_TOOLS_BINARY_DIR}/llvm-dis" "${CMAKE_BINARY_DIR}/models-32.bc"
            "${CMAKE_BINARY_DIR}/models-64.bc")
  set_tests_properties(vereda/model_attributes PROPERTIES LABELS vereda TIMEOUT 60)
  foreach(width 32 64)
    add_test(NAME vereda/witness_input_${width}
      COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/witness_input.py"
              "${CMAKE_SOURCE_DIR}/vereda" $<TARGET_FILE:vereda-bin>
              "${LLVM_TOOLS_BINARY_DIR}/clang" "-m${width}")
    set_tests_properties(vereda/witness_input_${width} PROPERTIES LABELS vereda TIMEOUT 180)
  endforeach()
  add_test(NAME vereda/frontend_options
    COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/frontend_options.py"
            "${CMAKE_SOURCE_DIR}/vereda" $<TARGET_FILE:vereda-bin> "${LLVM_TOOLS_BINARY_DIR}/clang")
  set_tests_properties(vereda/frontend_options PROPERTIES LABELS vereda TIMEOUT 60)
  add_test(NAME vereda/metamorphic_runner
    COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/metamorphic_runner.py"
            $<TARGET_FILE:vereda-bin> "${LLVM_TOOLS_BINARY_DIR}/clang")
  set_tests_properties(vereda/metamorphic_runner PROPERTIES LABELS vereda TIMEOUT 120)
  add_test(NAME vereda/ir_verify
    COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/ir_verify.py"
            $<TARGET_FILE:vereda-bin> "${LLVM_TOOLS_BINARY_DIR}/opt"
            "${CMAKE_CURRENT_SOURCE_DIR}/vereda/loop_thread_phi_existing_edge.ll")
  set_tests_properties(vereda/ir_verify PROPERTIES LABELS vereda TIMEOUT 60)
  # The models compile without FP contraction, as vereda compiles programs:
  # no a * b + c may become llvm.fmuladd, which the encoder rounds once.
  add_test(NAME vereda/models_unfused
    COMMAND sh -c "! for bc; do \"$0\" -o - \"$bc\"; done | grep llvm.fmuladd"
            "${LLVM_TOOLS_BINARY_DIR}/llvm-dis"
            "${CMAKE_BINARY_DIR}/models-32.bc" "${CMAKE_BINARY_DIR}/models-64.bc")
  set_tests_properties(vereda/models_unfused PROPERTIES LABELS vereda TIMEOUT 60)
endif()

file(GLOB suites LIST_DIRECTORIES true RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}"
     "${CMAKE_CURRENT_SOURCE_DIR}/*")
foreach(suite IN LISTS suites)
  if(NOT IS_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/${suite}")
    continue()
  endif()
  file(GLOB tests LIST_DIRECTORIES false CONFIGURE_DEPENDS
       "${CMAKE_CURRENT_SOURCE_DIR}/${suite}/*.c"
       "${CMAKE_CURRENT_SOURCE_DIR}/${suite}/*.i"
       "${CMAKE_CURRENT_SOURCE_DIR}/${suite}/*.ll"
       "${CMAKE_CURRENT_SOURCE_DIR}/${suite}/*.rs"
       "${CMAKE_CURRENT_SOURCE_DIR}/${suite}/*/main.c")
  foreach(test IN LISTS tests)
    # The last extension only: some test names hold dots.
    get_filename_component(name "${test}" NAME_WLE)
    if(name STREQUAL "main")
      get_filename_component(name "${test}" DIRECTORY)
      get_filename_component(name "${name}" NAME)
    endif()
    # Reconfigure when RUN lines change, not only when files are added.
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${test}")
    file(STRINGS "${test}" runs REGEX "^[ \t]*(//|;)[ \t]*RUN:")
    list(LENGTH runs run_count)
    if(run_count EQUAL 0)
      set(run_count 1)
    endif()
    # run.py stops the run itself and reports it as skipped; ctest's limit is
    # only a backstop.
    set(test_timeout "${REGRESS_TIMEOUT}")
    if(suite STREQUAL "vereda" AND name MATCHES "^opaque_escape_memcpy_loop_(false|safe)$")
      # Bound the provenance-DAG regression independently of the suite limit.
      set(test_timeout 30)
    endif()
    math(EXPR backstop "${test_timeout} + 60")
    # run.py exits 77 for a KNOWNBUG or FUTURE test that fails as expected.
    foreach(run_index RANGE 1 ${run_count})
      set(run_name "${suite}/${name}")
      if(run_index GREATER 1)
        string(APPEND run_name "@run${run_index}")
      endif()
      add_test(NAME "${run_name}"
               COMMAND "${CMAKE_CURRENT_SOURCE_DIR}/run.py"
                       --vereda "${CMAKE_SOURCE_DIR}/vereda" --bin $<TARGET_FILE:vereda-bin>
                       --clang "${LLVM_TOOLS_BINARY_DIR}/clang" --timeout "${test_timeout}"
                       --memory-limit "${REGRESS_MEMORY_LIMIT}" --run-index "${run_index}"
                       "${test}")
      set_tests_properties("${run_name}" PROPERTIES LABELS "${suite}" TIMEOUT "${backstop}")
      # Solver counterexamples and provenance cost regressions must not skip.
      if(NOT (suite STREQUAL "vereda" AND name MATCHES "^(solver_(a1|a7b|big3|prime_branch)_false|opaque_escape_memcpy_loop_(false|safe))$"))
        set_tests_properties("${run_name}" PROPERTIES SKIP_RETURN_CODE 77)
      endif()
    endforeach()
  endforeach()
endforeach()

# Explicit target because each guard needs a separate rebuild. Use the
# configured dependencies even when they live outside the copied sources.
if(TARGET libvereda)
  add_custom_target(check-guard-mutation
    COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/check_guard_mutation.py" --ci
            --work "${CMAKE_BINARY_DIR}/scratch/guard-mutation"
            --clang "${LLVM_TOOLS_BINARY_DIR}/clang" --cxx "${CMAKE_CXX_COMPILER}"
            --llvm-dir "${LLVM_DIR}" --rustc "${RUSTC_EXECUTABLE}"
            --camada "${camada_DIR}" --mimalloc "${MIMALLOC_SOURCE_DIR}"
    USES_TERMINAL VERBATIM)
endif()


add_test(NAME vereda/cli_split COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/cli_split.py"
         "${CMAKE_SOURCE_DIR}/vereda" $<TARGET_FILE:vereda-bin>)
set_tests_properties(vereda/cli_split PROPERTIES LABELS vereda TIMEOUT 60)
