
#include "allocation.h"
#include "memory.h"
#include "statistics.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static int tests_run = 0;
static int tests_passed = 0;

#define ASSERT_TRUE(cond, msg)                                                      \
    do {                                                                            \
        if (!(cond)) {                                                              \
            fprintf(stderr, "  [FAIL] %s (line %d)\n", (msg), __LINE__);           \
            return false;                                                           \
        }                                                                           \
    } while (0)

#define RUN_TEST(fn)                                                                \
    do {                                                                            \
        tests_run++;                                                                \
        printf("Running %-40s ... ", #fn);                                          \
        if (fn()) {                                                                 \
            tests_passed++;                                                         \
            printf("PASS\n");                                                       \
        } else {                                                                    \
            printf("FAIL\n");                                                       \
        }                                                                           \
    } while (0)

static bool test_memory_initialization(void) {
    MemoryManager mgr;
    mem_manager_construct(&mgr);

    ASSERT_TRUE(mem_init(&mgr, 0) == MEM_ERR_INVALID_SIZE, "zero size rejected");
    ASSERT_TRUE(mem_init(&mgr, 1024) == MEM_OK, "init 1024 KB succeeds");
    ASSERT_TRUE(mgr.initialized, "manager marked initialized");
    ASSERT_TRUE(mgr.head != NULL, "head block created");
    ASSERT_TRUE(mgr.head->start_addr == 0, "starts at address 0");
    ASSERT_TRUE(mgr.head->size == 1024, "size equals 1024");
    ASSERT_TRUE(!mgr.head->is_allocated, "initial block is free");
    ASSERT_TRUE(mgr.head->next == NULL, "single initial block");
    ASSERT_TRUE(mem_verify_integrity(&mgr), "integrity valid");

    mem_destroy(&mgr);
    return true;
}

static bool test_first_fit_allocation(void) {
    MemoryManager mgr;
    mem_manager_construct(&mgr);
    ASSERT_TRUE(mem_init(&mgr, 1000) == MEM_OK, "init");

    ASSERT_TRUE(mem_allocate(&mgr, 1, "P1", 200, ALLOC_FIRST_FIT, NULL) == MEM_OK, "P1");
    ASSERT_TRUE(mem_allocate(&mgr, 2, "P2", 300, ALLOC_FIRST_FIT, NULL) == MEM_OK, "P2");
    ASSERT_TRUE(mem_allocate(&mgr, 3, "P3", 200, ALLOC_FIRST_FIT, NULL) == MEM_OK, "P3");
    ASSERT_TRUE(mem_deallocate(&mgr, 2, NULL, NULL) == MEM_OK, "free P2");

    ASSERT_TRUE(mem_allocate(&mgr, 4, "P4", 150, ALLOC_FIRST_FIT, NULL) == MEM_OK, "P4");
    ASSERT_TRUE(mgr.head->next != NULL, "second block exists");
    ASSERT_TRUE(mgr.head->next->is_allocated && mgr.head->next->process_id == 4,
                "P4 at addr 200");
    ASSERT_TRUE(mgr.head->next->start_addr == 200 && mgr.head->next->size == 150,
                "exact range");
    ASSERT_TRUE(mem_verify_integrity(&mgr), "integrity valid");

    mem_destroy(&mgr);
    return true;
}

static bool test_best_fit_allocation(void) {
    MemoryManager mgr;
    mem_manager_construct(&mgr);
    ASSERT_TRUE(mem_init(&mgr, 1000) == MEM_OK, "init");

    ASSERT_TRUE(mem_allocate(&mgr, 1, "P1", 100, ALLOC_FIRST_FIT, NULL) == MEM_OK, "P1");
    ASSERT_TRUE(mem_allocate(&mgr, 2, "P2", 400, ALLOC_FIRST_FIT, NULL) == MEM_OK, "P2");
    ASSERT_TRUE(mem_allocate(&mgr, 3, "P3", 100, ALLOC_FIRST_FIT, NULL) == MEM_OK, "P3");
    ASSERT_TRUE(mem_allocate(&mgr, 4, "P4", 200, ALLOC_FIRST_FIT, NULL) == MEM_OK, "P4");
    ASSERT_TRUE(mem_deallocate(&mgr, 2, NULL, NULL) == MEM_OK, "free P2");
    ASSERT_TRUE(mem_deallocate(&mgr, 4, NULL, NULL) == MEM_OK, "free P4");

    ASSERT_TRUE(mem_allocate(&mgr, 5, "P5", 50, ALLOC_FIRST_FIT, NULL) == MEM_OK, "P5");
    ASSERT_TRUE(mem_allocate(&mgr, 6, "P6", 220, ALLOC_BEST_FIT, NULL) == MEM_OK, "P6");

    const MemoryBlock *curr = mgr.head;
    bool found_p6_at_150 = false;

    while (curr != NULL) {
        if (curr->is_allocated && curr->process_id == 6 &&
            curr->start_addr == 150) {
            found_p6_at_150 = true;
        }
        curr = curr->next;
    }

    ASSERT_TRUE(found_p6_at_150, "Best Fit selected smallest suitable block");
    ASSERT_TRUE(mem_verify_integrity(&mgr), "integrity valid");

    mem_destroy(&mgr);
    return true;
}

static bool test_worst_fit_allocation(void) {
    MemoryManager mgr;
    mem_manager_construct(&mgr);
    ASSERT_TRUE(mem_init(&mgr, 1000) == MEM_OK, "init");

    ASSERT_TRUE(mem_allocate(&mgr, 1, "P1", 100, ALLOC_FIRST_FIT, NULL) == MEM_OK, "P1");
    ASSERT_TRUE(mem_allocate(&mgr, 2, "P2", 200, ALLOC_FIRST_FIT, NULL) == MEM_OK, "P2");
    ASSERT_TRUE(mem_allocate(&mgr, 3, "P3", 100, ALLOC_FIRST_FIT, NULL) == MEM_OK, "P3");
    ASSERT_TRUE(mem_deallocate(&mgr, 2, NULL, NULL) == MEM_OK, "free P2");

    ASSERT_TRUE(mem_allocate(&mgr, 4, "P4", 150, ALLOC_WORST_FIT, NULL) == MEM_OK, "P4");

    const MemoryBlock *curr = mgr.head;
    bool found_p4_at_400 = false;

    while (curr != NULL) {
        if (curr->is_allocated && curr->process_id == 4 &&
            curr->start_addr == 400) {
            found_p4_at_400 = true;
        }
        curr = curr->next;
    }

    ASSERT_TRUE(found_p4_at_400, "Worst Fit selected largest suitable block");
    ASSERT_TRUE(mem_verify_integrity(&mgr), "integrity valid");

    mem_destroy(&mgr);
    return true;
}

static bool test_exact_size_allocation(void) {
    MemoryManager mgr;
    mem_manager_construct(&mgr);
    ASSERT_TRUE(mem_init(&mgr, 512) == MEM_OK, "init 512");
    ASSERT_TRUE(mem_allocate(&mgr, 10, "ExactProc", 512, ALLOC_BEST_FIT, NULL) == MEM_OK,
                "exact alloc");
    ASSERT_TRUE(mgr.head->size == 512 && mgr.head->is_allocated, "full block allocated");
    ASSERT_TRUE(mgr.head->next == NULL, "no zero-size remainder node created");
    ASSERT_TRUE(mem_verify_integrity(&mgr), "integrity valid");

    mem_destroy(&mgr);
    return true;
}

static bool test_insufficient_contiguous_memory(void) {
    MemoryManager mgr;
    mem_manager_construct(&mgr);
    ASSERT_TRUE(mem_init(&mgr, 600) == MEM_OK, "init 600");

    ASSERT_TRUE(mem_allocate(&mgr, 1, "A", 200, ALLOC_FIRST_FIT, NULL) == MEM_OK, "A");
    ASSERT_TRUE(mem_allocate(&mgr, 2, "B", 200, ALLOC_FIRST_FIT, NULL) == MEM_OK, "B");
    ASSERT_TRUE(mem_allocate(&mgr, 3, "C", 200, ALLOC_FIRST_FIT, NULL) == MEM_OK, "C");
    ASSERT_TRUE(mem_deallocate(&mgr, 1, NULL, NULL) == MEM_OK, "free A");
    ASSERT_TRUE(mem_deallocate(&mgr, 3, NULL, NULL) == MEM_OK, "free C");

    ASSERT_TRUE(mem_allocate(&mgr, 4, "Big", 300, ALLOC_FIRST_FIT, NULL) ==
                    MEM_ERR_NO_SUITABLE_BLOCK,
                "300 fails despite 400 total free");
    ASSERT_TRUE(mem_verify_integrity(&mgr), "integrity valid");

    mem_destroy(&mgr);
    return true;
}

static bool test_duplicate_process_rejection(void) {
    MemoryManager mgr;
    mem_manager_construct(&mgr);
    ASSERT_TRUE(mem_init(&mgr, 512) == MEM_OK, "init");

    ASSERT_TRUE(mem_allocate(&mgr, 42, "Alpha", 128, ALLOC_FIRST_FIT, NULL) == MEM_OK,
                "first alloc");
    ASSERT_TRUE(mem_allocate(&mgr, 42, "AlphaDup", 64, ALLOC_BEST_FIT, NULL) ==
                    MEM_ERR_DUPLICATE_PROCESS,
                "duplicate PID rejected");
    ASSERT_TRUE(mem_verify_integrity(&mgr), "integrity valid");

    mem_destroy(&mgr);
    return true;
}

static bool test_successful_deallocation_and_double_free_prevention(void) {
    MemoryManager mgr;
    mem_manager_construct(&mgr);
    ASSERT_TRUE(mem_init(&mgr, 512) == MEM_OK, "init");
    ASSERT_TRUE(mem_allocate(&mgr, 7, "Worker", 128, ALLOC_FIRST_FIT, NULL) == MEM_OK,
                "alloc");

    size_t freed = 0;
    ASSERT_TRUE(mem_deallocate(&mgr, 7, &freed, NULL) == MEM_OK, "first dealloc succeeds");
    ASSERT_TRUE(freed == 128, "freed size matches 128");
    ASSERT_TRUE(mem_deallocate(&mgr, 7, NULL, NULL) == MEM_ERR_PROCESS_NOT_FOUND,
                "second dealloc rejected");
    ASSERT_TRUE(mem_verify_integrity(&mgr), "integrity valid");

    mem_destroy(&mgr);
    return true;
}

static bool test_adjacent_block_merging(void) {
    MemoryManager mgr;
    mem_manager_construct(&mgr);
    ASSERT_TRUE(mem_init(&mgr, 900) == MEM_OK, "init 900");

    ASSERT_TRUE(mem_allocate(&mgr, 1, "P1", 300, ALLOC_FIRST_FIT, NULL) == MEM_OK, "P1");
    ASSERT_TRUE(mem_allocate(&mgr, 2, "P2", 300, ALLOC_FIRST_FIT, NULL) == MEM_OK, "P2");
    ASSERT_TRUE(mem_allocate(&mgr, 3, "P3", 300, ALLOC_FIRST_FIT, NULL) == MEM_OK, "P3");

    size_t merged = 0;
    ASSERT_TRUE(mem_deallocate(&mgr, 1, NULL, &merged) == MEM_OK, "free P1");
    ASSERT_TRUE(merged == 0, "no merge on single free block");
    ASSERT_TRUE(mem_deallocate(&mgr, 3, NULL, &merged) == MEM_OK, "free P3");
    ASSERT_TRUE(merged == 0, "P1 and P3 separated by P2");

    ASSERT_TRUE(mem_deallocate(&mgr, 2, NULL, &merged) == MEM_OK, "free P2");
    ASSERT_TRUE(merged == 2, "merged left and right neighbors");
    ASSERT_TRUE(mgr.head->size == 900 && !mgr.head->is_allocated &&
                    mgr.head->next == NULL,
                "single 900 KB free block restored");
    ASSERT_TRUE(mem_verify_integrity(&mgr), "integrity valid");

    mem_destroy(&mgr);
    return true;
}

static bool test_memory_statistics_validation(void) {
    MemoryManager mgr;
    mem_manager_construct(&mgr);
    ASSERT_TRUE(mem_init(&mgr, 1000) == MEM_OK, "init 1000");

    ASSERT_TRUE(mem_allocate(&mgr, 1, "P1", 200, ALLOC_FIRST_FIT, NULL) == MEM_OK, "P1");
    ASSERT_TRUE(mem_allocate(&mgr, 2, "P2", 100, ALLOC_FIRST_FIT, NULL) == MEM_OK, "P2");
    ASSERT_TRUE(mem_allocate(&mgr, 3, "P3", 300, ALLOC_FIRST_FIT, NULL) == MEM_OK, "P3");
    ASSERT_TRUE(mem_deallocate(&mgr, 1, NULL, NULL) == MEM_OK, "free P1");

    MemoryStats stats;
    ASSERT_TRUE(mem_compute_stats(&mgr, &stats) == MEM_OK, "compute stats");
    ASSERT_TRUE(stats.total_memory == 1000, "total 1000");
    ASSERT_TRUE(stats.allocated_memory == 400, "allocated 400");
    ASSERT_TRUE(stats.free_memory == 600, "free 600");
    ASSERT_TRUE(stats.largest_free_block == 400, "largest free 400");
    ASSERT_TRUE(stats.free_block_count == 2, "2 free blocks");
    ASSERT_TRUE(stats.allocated_block_count == 2, "2 allocated blocks");
    ASSERT_TRUE(fabs(stats.utilization_percent - 40.0) < 1e-6, "utilization 40%");
    ASSERT_TRUE(fabs(stats.external_fragmentation_percent - (100.0 / 3.0)) < 1e-4,
                "fragmentation 33.33%");

    ASSERT_TRUE(mem_allocate(&mgr, 4, "P4", 400, ALLOC_BEST_FIT, NULL) == MEM_OK, "P4");
    ASSERT_TRUE(mem_allocate(&mgr, 5, "P5", 200, ALLOC_BEST_FIT, NULL) == MEM_OK, "P5");
    ASSERT_TRUE(mem_compute_stats(&mgr, &stats) == MEM_OK, "stats when full");
    ASSERT_TRUE(stats.free_memory == 0 && stats.external_fragmentation_percent == 0.0,
                "zero free memory returns 0% fragmentation safely");

    mem_destroy(&mgr);
    return true;
}

/* New tests: allocation failure diagnosis. */

static bool test_diagnosis_insufficient_total_memory(void) {
    MemoryManager mgr;
    AllocationDiagnosisReport report;

    mem_manager_construct(&mgr);
    ASSERT_TRUE(mem_init(&mgr, 500) == MEM_OK, "initialize 500 units");
    ASSERT_TRUE(mem_allocate(&mgr, 1, "Worker", 400, ALLOC_FIRST_FIT, NULL) == MEM_OK,
                "allocate 400 units");

    ASSERT_TRUE(alloc_diagnose_request(&mgr, 200, &report) == MEM_OK,
                "diagnosis succeeds");
    ASSERT_TRUE(report.diagnosis == ALLOC_DIAGNOSIS_INSUFFICIENT_TOTAL_MEMORY,
                "insufficient total memory identified");
    ASSERT_TRUE(report.requested_size == 200, "requested size recorded");
    ASSERT_TRUE(report.total_free_memory == 100, "total free memory is 100");
    ASSERT_TRUE(report.largest_free_block == 100, "largest free block is 100");
    ASSERT_TRUE(report.additional_contiguous_needed == 0,
                "contiguous deficit is not used for total shortage");
    ASSERT_TRUE(mem_verify_integrity(&mgr), "memory integrity preserved");

    mem_destroy(&mgr);
    return true;
}

static bool test_diagnosis_external_fragmentation(void) {
    MemoryManager mgr;
    AllocationDiagnosisReport report;

    mem_manager_construct(&mgr);
    ASSERT_TRUE(mem_init(&mgr, 600) == MEM_OK, "initialize 600 units");

    ASSERT_TRUE(mem_allocate(&mgr, 1, "A", 200, ALLOC_FIRST_FIT, NULL) == MEM_OK, "A");
    ASSERT_TRUE(mem_allocate(&mgr, 2, "B", 200, ALLOC_FIRST_FIT, NULL) == MEM_OK, "B");
    ASSERT_TRUE(mem_allocate(&mgr, 3, "C", 200, ALLOC_FIRST_FIT, NULL) == MEM_OK, "C");
    ASSERT_TRUE(mem_deallocate(&mgr, 1, NULL, NULL) == MEM_OK, "free A");
    ASSERT_TRUE(mem_deallocate(&mgr, 3, NULL, NULL) == MEM_OK, "free C");

    ASSERT_TRUE(alloc_diagnose_request(&mgr, 300, &report) == MEM_OK,
                "diagnosis succeeds");
    ASSERT_TRUE(report.diagnosis == ALLOC_DIAGNOSIS_EXTERNAL_FRAGMENTATION,
                "external fragmentation identified");
    ASSERT_TRUE(report.requested_size == 300, "requested size recorded");
    ASSERT_TRUE(report.total_free_memory == 400, "total free memory is 400");
    ASSERT_TRUE(report.largest_free_block == 200, "largest free block is 200");
    ASSERT_TRUE(report.additional_contiguous_needed == 100,
                "100 additional contiguous units needed");

    ASSERT_TRUE(mem_verify_integrity(&mgr), "memory integrity preserved");

    mem_destroy(&mgr);
    return true;
}

static bool test_diagnosis_feasible_request(void) {
    MemoryManager mgr;
    AllocationDiagnosisReport report;

    mem_manager_construct(&mgr);
    ASSERT_TRUE(mem_init(&mgr, 512) == MEM_OK, "initialize 512 units");
    ASSERT_TRUE(mem_allocate(&mgr, 1, "Worker", 128, ALLOC_FIRST_FIT, NULL) == MEM_OK,
                "allocate 128 units");

    ASSERT_TRUE(alloc_diagnose_request(&mgr, 200, &report) == MEM_OK,
                "diagnosis succeeds");
    ASSERT_TRUE(report.diagnosis == ALLOC_DIAGNOSIS_FEASIBLE,
                "request is feasible");
    ASSERT_TRUE(report.total_free_memory == 384, "total free memory is 384");
    ASSERT_TRUE(report.largest_free_block == 384, "largest free block is 384");
    ASSERT_TRUE(report.additional_contiguous_needed == 0,
                "no additional contiguous memory needed");

    ASSERT_TRUE(mem_verify_integrity(&mgr), "memory integrity preserved");

    mem_destroy(&mgr);
    return true;
}

static bool test_diagnosis_argument_validation(void) {
    MemoryManager mgr;
    AllocationDiagnosisReport report;

    mem_manager_construct(&mgr);

    ASSERT_TRUE(alloc_diagnose_request(&mgr, 100, &report) == MEM_ERR_NOT_INITIALIZED,
                "uninitialized manager rejected");
    ASSERT_TRUE(alloc_diagnose_request(NULL, 100, &report) == MEM_ERR_INVALID_ARG,
                "null manager rejected");
    ASSERT_TRUE(alloc_diagnose_request(&mgr, 100, NULL) == MEM_ERR_INVALID_ARG,
                "null report rejected");
    ASSERT_TRUE(alloc_diagnose_request(&mgr, 0, &report) == MEM_ERR_NOT_INITIALIZED,
                "uninitialized check occurs before zero-size validation");

    ASSERT_TRUE(mem_init(&mgr, 256) == MEM_OK, "initialize manager");
    ASSERT_TRUE(alloc_diagnose_request(&mgr, 0, &report) == MEM_ERR_INVALID_SIZE,
                "zero-size request rejected");

    mem_destroy(&mgr);
    return true;
}
int main(void) {
    printf("==================================================\n");
    printf("        MemForge Automated Verification Suite     \n");
    printf("==================================================\n");

    RUN_TEST(test_memory_initialization);
    RUN_TEST(test_first_fit_allocation);
    RUN_TEST(test_best_fit_allocation);
    RUN_TEST(test_worst_fit_allocation);
    RUN_TEST(test_exact_size_allocation);
    RUN_TEST(test_insufficient_contiguous_memory);
    RUN_TEST(test_duplicate_process_rejection);
    RUN_TEST(test_successful_deallocation_and_double_free_prevention);
    RUN_TEST(test_adjacent_block_merging);
    RUN_TEST(test_memory_statistics_validation);

    RUN_TEST(test_diagnosis_insufficient_total_memory);
    RUN_TEST(test_diagnosis_external_fragmentation);
    RUN_TEST(test_diagnosis_feasible_request);
    RUN_TEST(test_diagnosis_argument_validation);

    printf("==================================================\n");
    printf("Results: %d / %d tests passed.\n", tests_passed, tests_run);
    printf("==================================================\n");

    return (tests_passed == tests_run) ? EXIT_SUCCESS : EXIT_FAILURE;
}
