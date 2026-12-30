
#ifndef MEMFORGE_ALLOCATION_H
#define MEMFORGE_ALLOCATION_H

#include "memory.h"

typedef enum {
    ALLOC_FIRST_FIT = 1,
    ALLOC_BEST_FIT = 2,
    ALLOC_WORST_FIT = 3
} AllocationStrategy;

/*
 * Describes why a memory allocation request can or cannot
 * be satisfied by the current memory layout.
 */
typedef enum {
    ALLOC_DIAGNOSIS_FEASIBLE = 0,
    ALLOC_DIAGNOSIS_INSUFFICIENT_TOTAL_MEMORY,
    ALLOC_DIAGNOSIS_EXTERNAL_FRAGMENTATION
} AllocationDiagnosis;

typedef struct {
    AllocationDiagnosis diagnosis;
    size_t requested_size;
    size_t total_free_memory;
    size_t largest_free_block;
    size_t additional_contiguous_needed;
} AllocationDiagnosisReport;

MemStatus mem_allocate(MemoryManager *mgr,
                       int process_id,
                       const char *process_name,
                       size_t request_size,
                       AllocationStrategy strategy,
                       uint32_t *out_block_id);

MemStatus mem_deallocate(MemoryManager *mgr,
                         int process_id,
                         size_t *out_freed_size,
                         size_t *out_merged_count);

/*
 * Analyzes the current free-memory layout without modifying it.
 */
MemStatus alloc_diagnose_request(const MemoryManager *mgr,
                                 size_t request_size,
                                 AllocationDiagnosisReport *report);

const char *alloc_strategy_name(AllocationStrategy strategy);

#endif /* MEMFORGE_ALLOCATION_H */
