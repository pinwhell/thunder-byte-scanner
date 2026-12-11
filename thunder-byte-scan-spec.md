# Thunder Byte Scanner (TBS)
## Technical Architecture & Implementation Specification

**Project:** Thunder Byte Scanner  
**Abbreviation:** TBS  
**Language:** C  
**Target Standard:** C11  
**Architecture:** Modular, compilation-oriented, multi-pattern scanning engine  
**Execution:** Scalar and SIMD backends  
**Primary Goal:** High-performance multi-pattern masked memory scanning.

---

# 1. Technical Overview

This document defines the internal technical architecture of Thunder Byte Scanner.

It describes how the conceptual components defined in the System Architecture are implemented in C.

The technical architecture is divided into the following areas:

1. Source organization.
2. Internal data structures.
3. Scanner implementation.
4. Target implementation.
5. Pattern representation.
6. Signature parsing.
7. Pattern normalization.
8. Pattern classification.
9. Execution planning.
10. Filtering algorithms.
11. Pattern verification.
12. SIMD backends.
13. Region scheduling.
14. Match collection.
15. Memory management.
16. Concurrency.
17. Error handling.
18. Testing.
19. Benchmarking.
20. Implementation roadmap.

The implementation must preserve the fundamental TBS model:

```text
SCANNER
   |
   v
TARGET
   |
   +-- PATTERN
   |      |
   |      +-- REGION
   |      +-- REGION
   |
   +-- PATTERN
   |      |
   |      +-- REGION
   |
   +-- PATTERN
          |
          +-- REGION
```

Internal optimization must never change the logical relationship between patterns and regions.

---

# 2. Source Code Organization

The project should be divided into independent modules.

```text
thunder-byte-scanner/
|
+-- include/
|   |
|   +-- thunder_byte_scanner.h
|
+-- src/
|   |
|   +-- core/
|   |   |
|   |   +-- tbs_scanner.c
|   |   +-- tbs_target.c
|   |   +-- tbs_scan.c
|   |   +-- tbs_status.c
|   |
|   +-- pattern/
|   |   |
|   |   +-- tbs_parser.c
|   |   +-- tbs_pattern.c
|   |   +-- tbs_normalize.c
|   |   +-- tbs_classify.c
|   |
|   +-- engine/
|   |   |
|   |   +-- tbs_engine.c
|   |   +-- tbs_scheduler.c
|   |   +-- tbs_filter.c
|   |   +-- tbs_verify.c
|   |   +-- tbs_match.c
|   |
|   +-- backend/
|   |   |
|   |   +-- tbs_backend.c
|   |   +-- tbs_cpu.c
|   |   +-- tbs_scalar.c
|   |   +-- tbs_sse42.c
|   |   +-- tbs_avx2.c
|   |   +-- tbs_avx512.c
|   |
|   +-- memory/
|   |   |
|   |   +-- tbs_memory.c
|   |   +-- tbs_buffer.c
|   |
|   +-- internal/
|       |
|       +-- tbs_internal.h
|       +-- tbs_types.h
|       +-- tbs_config.h
|
+-- tests/
|   |
|   +-- test_parser.c
|   +-- test_patterns.c
|   +-- test_regions.c
|   +-- test_scalar.c
|   +-- test_simd.c
|   +-- test_matches.c
|   +-- test_backends.c
|   +-- test_memory.c
|   +-- test_api.c
|
+-- benchmarks/
|   |
|   +-- benchmark_single.c
|   +-- benchmark_multi.c
|   +-- benchmark_regions.c
|   +-- benchmark_backends.c
|
+-- examples/
|   |
|   +-- example.c
|
+-- CMakeLists.txt
+-- README.md
+-- LICENSE
```

## 2.1. Module responsibilities

| Module | Responsibility |
|---|---|
| `core` | Public object lifecycle and scan entry points |
| `pattern` | Parsing, normalization, and classification |
| `engine` | Execution planning, filtering, verification, and results |
| `backend` | CPU detection and execution implementations |
| `memory` | Allocation and reusable buffers |
| `internal` | Private types and shared internal declarations |

Modules should communicate through private internal interfaces rather than depending on unrelated implementation details.

---

# 3. Internal Type System

TBS should use explicit internal types to distinguish public API objects from their compiled representations.

The following structures are architectural proposals. Their exact fields may evolve as implementation and benchmarking reveal better representations.

## 3.1. Pattern byte

Every signature byte is represented by a value and a mask.

```c
typedef struct tbs_byte_t {
    uint8_t value;
    uint8_t mask;
} tbs_byte_t;
```

The mask determines which bits must match.

Comparison:

```c
static inline int tbs_byte_matches(
    uint8_t memory,
    tbs_byte_t pattern
) {
    return ((memory ^ pattern.value) & pattern.mask) == 0;
}
```

Examples:

| Signature | Value | Mask |
|---|---:|---:|
| `48` | `0x48` | `0xff` |
| `?` | `0x00` | `0x00` |
| `??` | `0x00` | `0x00` |
| `b'01001000` | `0x48` | `0xff` |
| `b'01001???` | `0x48` | `0xf8` |
| `b'????1010` | `0x0a` | `0x0f` |

This representation supports hexadecimal, full-byte wildcards, and partial-bit wildcards using one comparison model.

## 3.2. Internal pattern

```c
typedef struct tbs_pattern_internal_t {
    uint32_t id;

    tbs_byte_t *bytes;
    size_t length;

    tbs_region_t *regions;
    size_t region_count;

    const void *user_data;

    size_t fixed_byte_count;
    size_t fixed_bit_count;

    struct tbs_pattern_stats_t stats;

    struct tbs_pattern_exec_t exec;
} tbs_pattern_internal_t;
```

Responsibilities:

- Store the normalized signature.
- Preserve the original pattern identifier.
- Maintain the associated region descriptors.
- Retain borrowed user metadata.
- Store classification information.
- Reference execution metadata.

The pattern identifier must always correspond to its original position in the user's pattern array.

## 3.3. Pattern statistics

```c
typedef struct tbs_pattern_stats_t {
    size_t fixed_bytes;
    size_t wildcard_bytes;
    size_t fixed_bits;

    size_t first_fixed_byte;
    size_t last_fixed_byte;

    int fully_fixed;
    int fully_wildcard;
} tbs_pattern_stats_t;
```

These statistics can be calculated during compilation.

They help select filtering and verification strategies.

## 3.4. Pattern execution metadata

```c
typedef struct tbs_pattern_exec_t {
    size_t anchor_offset;

    uint8_t anchor_value;
    uint8_t anchor_mask;

    uint32_t group_id;

    uint32_t strategy;
} tbs_pattern_exec_t;
```

This is a starting representation.

More sophisticated strategies may require multiple anchors or references to shared filtering structures.

## 3.5. Internal target

```c
typedef struct tbs_target_t {
    tbs_scanner_t *scanner;

    tbs_pattern_internal_t *patterns;
    size_t pattern_count;

    struct tbs_execution_plan_t *plan;

    size_t memory_usage;
} tbs_target_t;
```

The target owns all compiled pattern data and execution metadata.

It does not own the underlying memory buffers referenced by its regions.

## 3.6. Internal scanner

```c
typedef struct tbs_scanner_t {
    tbs_backend_t backend;

    uint32_t cpu_features;

    const struct tbs_backend_ops_t *ops;
} tbs_scanner_t;
```

The scanner stores the selected execution backend and CPU capabilities.

## 3.7. Execution task

```c
typedef struct tbs_scan_task_t {
    uint32_t pattern_id;
    uint32_t region_id;

    const uint8_t *data;
    size_t size;
} tbs_scan_task_t;
```

A task represents one pattern evaluated against one associated region.

Tasks may be reordered internally, but their identifiers must remain unchanged.

## 3.8. Scan context

```c
typedef struct tbs_scan_context_t {
    tbs_target_t *target;

    tbs_callback_t callback;
    void *user_data;

    struct tbs_match_buffer_t matches;

    int stopped;
} tbs_scan_context_t;
```

The scan context stores temporary state belonging to one scanning operation.

It must not contain mutable state shared accidentally between independent scans.

---

# 4. Scanner Implementation

The scanner is responsible for initialization and backend configuration.

Public creation:

```c
tbs_scanner_t *tbs_create(tbs_backend_t backend);
```

Internal creation sequence:

```text
tbs_create()
     |
     v
VALIDATE BACKEND
     |
     v
DETECT CPU FEATURES
     |
     v
SELECT EXECUTION BACKEND
     |
     v
INITIALIZE BACKEND
     |
     v
ALLOCATE SCANNER
     |
     v
RETURN SCANNER
```

## 4.1. CPU feature detection

CPU detection must be implemented separately from backend execution.

Conceptual feature flags:

```c
enum {
    TBS_CPU_SSE42  = 1u << 0,
    TBS_CPU_AVX2   = 1u << 1,
    TBS_CPU_AVX512 = 1u << 2
};
```

The detection implementation must account for:

- CPU instruction support.
- Operating-system support for extended register state.
- Required XCR0 state.
- Backend-specific requirements.

The existence of an instruction in the CPU's feature list is not sufficient by itself to guarantee that the operating system permits its use.

## 4.2. Backend operations

```c
typedef struct tbs_backend_ops_t {
    void (*filter)(
        const uint8_t *data,
        size_t size,
        const void *filter_data,
        void *output
    );

    int (*verify)(
        const uint8_t *memory,
        const tbs_byte_t *pattern,
        size_t length
    );
} tbs_backend_ops_t;
```

The final interface should be driven by actual algorithms.

The backend interface should not force every implementation to use an inefficient common abstraction.

---

# 5. Target Compilation

Target creation is the main compilation entry point.

```c
tbs_status_t tbs_target_create(
    tbs_scanner_t *scanner,
    const tbs_pattern_t *patterns,
    size_t pattern_count,
    tbs_target_t **out_target
);
```

Compilation should follow these stages:

```text
INPUT PATTERNS
      |
      v
VALIDATION
      |
      v
SIGNATURE PARSING
      |
      v
NORMALIZATION
      |
      v
CLASSIFICATION
      |
      v
PATTERN GROUPING
      |
      v
EXECUTION PREPARATION
      |
      v
COMPILED TARGET
```

## 5.1. Validation

Before allocating the target, validate:

- Scanner pointer.
- Pattern array.
- Pattern count.
- Output pointer.
- Signature pointers.
- Region array pointers.
- Region counts.
- Region buffer validity for nonempty regions.
- Identifier representability.

Since public IDs use `uint32_t`, pattern and region indices must fit within that type.

For nonempty regions, the memory pointer must not be `NULL`.

Empty regions may be represented by a zero size and are skipped during execution.

## 5.2. Compilation ownership

During successful target creation:

- Signature strings are parsed and copied into compiled representation.
- Pattern descriptors are converted into internal structures.
- Region descriptors are copied.
- Region memory buffers remain borrowed.
- Pattern `user_data` remains borrowed.

The original signature strings and descriptor arrays may be released after successful creation.

Region memory and `user_data` must remain valid for as long as they are used.

## 5.3. Failure handling

Target creation should be transactional.

If any compilation stage fails:

1. Release partially allocated pattern data.
2. Release execution metadata.
3. Release target-owned memory.
4. Set `*out_target` to `NULL`.
5. Return the appropriate status.

The caller must never receive a partially initialized target.

---

# 6. Signature Parser

The parser converts textual signatures into normalized pattern bytes.

## 6.1. Supported syntax

Hexadecimal:

```text
48 8b 89 ff
```

Full-byte wildcard:

```text
?
??
```

Binary:

```text
b'01001000
```

Partial-bit wildcard:

```text
b'01001???
b'????1010
```

Binary tokens contain exactly eight characters after `b'`.

No closing quote is used.

## 6.2. Parsing stages

```text
SIGNATURE STRING
       |
       v
TOKEN RECOGNITION
       |
       v
TOKEN VALIDATION
       |
       v
VALUE/MASK CONVERSION
       |
       v
PATTERN BYTE ARRAY
```

## 6.3. Parsing hexadecimal tokens

For a hexadecimal token:

```text
48
```

The parser produces:

```c
value = 0x48;
mask  = 0xff;
```

## 6.4. Parsing full-byte wildcards

For either:

```text
?
??
```

The parser produces:

```c
value = 0x00;
mask  = 0x00;
```

## 6.5. Parsing binary tokens

For:

```text
b'01001???
```

The parser produces:

```c
value = 0x48;
mask  = 0xf8;
```

Each bit is processed from most significant to least significant.

For each character:

- `0`: leave the value bit clear and set the mask bit.
- `1`: set the value bit and the mask bit.
- `?`: leave both bits clear.

## 6.6. Parser errors

Reject:

- Invalid hexadecimal characters.
- Invalid token lengths.
- Binary tokens with fewer or more than eight bits.
- Invalid binary characters.
- Empty signatures.
- Unsupported syntax.
- Numeric overflow during length calculation.

Parsing should happen only during target creation.

---

# 7. Pattern Normalization

All signatures must be converted into a uniform internal representation.

Example:

```text
48 8b ?? b'01001??? 89 ff
```

Normalized:

```text
VALUE:
48 8b 00 48 89 ff

MASK:
ff ff 00 f8 ff ff
```

Normalization eliminates the need for format-specific matching logic.

After compilation, the execution engine works exclusively with normalized patterns.

---

# 8. Pattern Classification

Classification determines useful characteristics of each pattern.

For every pattern, calculate:

- Total length.
- Fixed-byte count.
- Wildcard-byte count.
- Fixed-bit count.
- First fixed-byte position.
- Last fixed-byte position.
- Fully fixed status.
- Fully wildcard status.

The classification should distinguish several useful cases.

## 8.1. Fully fixed patterns

Example:

```text
48 8b 11 22 89 ff
```

All bits are significant.

These patterns are suitable for exact-byte filtering and specialized search algorithms.

## 8.2. Partially masked patterns

Example:

```text
48 8b ?? ?? 89 ff
```

These patterns contain both fixed bytes and wildcards.

Filtering can use fixed portions before performing complete masked verification.

## 8.3. Partially fixed binary patterns

Example:

```text
b'01001000 b'01001??? 89 ff
```

These patterns require bit-level masks.

Their filtering and verification must respect the mask of every byte.

## 8.4. Fully wildcard patterns

Example:

```text
?? ?? ??
```

Every position of sufficient remaining length is a match.

The engine should handle this case without performing unnecessary byte comparisons.

---

# 9. Execution Planning

The execution planner creates an internal representation of how a target will be searched.

It may group patterns according to:

- Length.
- Number of fixed bytes.
- Mask distribution.
- Anchor characteristics.
- Selectivity.
- Backend compatibility.

Example:

```text
COMPILED PATTERNS
        |
        v
CLASSIFICATION
        |
        v
EXECUTION GROUPING
        |
   +----+----+
   |         |
   v         v
GROUP A   GROUP B
   |         |
LENGTH 6  LENGTH 8
   |         |
P0 P2 P5  P1 P3 P4
```

Grouping must preserve original pattern identifiers.

The execution planner should also avoid creating excessive metadata for small targets.

A simple target should remain simple.

---

# 10. Filtering Algorithms

Filtering reduces the number of full pattern verifications.

It is an optimization stage, not the final authority on whether a match exists.

## 10.1. Anchor selection

An anchor is a selective fixed portion of a pattern used to identify possible candidates.

For example:

```text
48 8b ?? ?? 89 ff
```

Possible fixed anchors include:

```text
48 8b
```

and:

```text
89 ff
```

The engine can search for a selective anchor and verify the complete signature only at candidate positions.

## 10.2. Anchor selection criteria

Consider:

- Fixed-byte count.
- Anchor length.
- Expected selectivity.
- Anchor position.
- Alignment requirements.
- Backend capabilities.

A longer, more selective anchor is not automatically faster.

Its effectiveness depends on the data distribution and search algorithm.

## 10.3. Candidate generation

A filter produces candidate offsets.

Every candidate must undergo full verification before becoming a match.

The filter must never report matches directly.

## 10.4. Multi-pattern filtering

For larger targets, TBS should investigate shared filtering opportunities.

Potential approaches:

- Shared fixed-byte filters.
- Common prefix grouping.
- Common suffix grouping.
- Multi-pattern exact-byte search.
- Group-specific anchor indexes.

These strategies should be introduced only when benchmarks show that they improve actual workloads.

---

# 11. Verification Engine

The verification engine confirms candidate matches.

## 11.1. Scalar reference implementation

```c
static inline int tbs_verify_scalar(
    const uint8_t *memory,
    const tbs_byte_t *pattern,
    size_t length
) {
    for (size_t i = 0; i < length; ++i) {
        if (((memory[i] ^ pattern[i].value) &
             pattern[i].mask) != 0) {
            return 0;
        }
    }

    return 1;
}
```

This implementation defines the reference semantics.

Every optimized backend must produce equivalent results.

## 11.2. Candidate bounds

For a pattern of length `L` and region size `S`:

```text
L > S:
    No possible match.

L <= S:
    Valid candidate count = S - L + 1.
```

The engine must avoid integer overflow when calculating offsets and candidate bounds.

## 11.3. Overlapping matches

Unless explicitly disabled in a future API, TBS should report overlapping matches.

For example:

```text
MEMORY:
41 41 41 41

PATTERN:
41 41
```

Matches:

```text
OFFSET 0
OFFSET 1
OFFSET 2
```

After finding a match, the engine must not automatically skip the pattern length.

---

# 12. SIMD Backend Architecture

The backend layer provides optimized execution implementations.

Supported backends:

```c
typedef enum tbs_backend_t {
    tbs_backend_auto = 0,
    tbs_backend_scalar,
    tbs_backend_sse42,
    tbs_backend_avx2,
    tbs_backend_avx512
} tbs_backend_t;
```

## 12.1. Scalar backend

Responsibilities:

- Reference filtering.
- Reference masked verification.
- Correctness baseline.
- Fallback execution.

## 12.2. SSE4.2 backend

Uses 128-bit SIMD capabilities where appropriate.

It should implement only operations that provide measurable benefits.

## 12.3. AVX2 backend

Uses 256-bit SIMD operations.

Potential applications:

- Parallel byte comparisons.
- Candidate filtering.
- Masked verification.
- Processing multiple candidate positions.

## 12.4. AVX-512 backend

Uses 512-bit SIMD capabilities where appropriate.

Potential advantages include wider comparisons and mask-register operations.

The implementation must account for processor-specific performance characteristics.

## 12.5. Backend dispatch

Backend selection must happen outside the hot scanning loop.

The scan engine should not repeatedly check CPU capabilities for every candidate.

The selected backend should be stored in the scanner or execution configuration.

## 12.6. SIMD correctness

Every backend must correctly handle:

- Unaligned memory.
- Partial vector blocks.
- Region boundaries.
- Pattern lengths smaller than vector width.
- Pattern lengths larger than vector width.
- Masked bytes.
- Overlapping matches.

SIMD loads must never read beyond valid region memory.

---

# 13. Region Scheduling

The scheduler converts pattern-region associations into executable tasks.

A task represents:

```text
ONE PATTERN + ONE REGION
```

For example:

```text
PATTERN 0
    REGION 0 -> TASK 0
    REGION 1 -> TASK 1

PATTERN 1
    REGION 0 -> TASK 2
    REGION 1 -> TASK 3
    REGION 2 -> TASK 4
```

Each task preserves:

- Original pattern ID.
- Original region ID.
- Region memory pointer.
- Region size.

The scheduler may reorder tasks for performance.

However, it must never merge independent regions into one logical search space.

## 13.1. Scheduling strategies

Potential scheduling strategies:

- Sequential task execution.
- Region-size ordering.
- Pattern-group ordering.
- Work partitioning for parallel execution.

The initial implementation should use a simple sequential scheduler.

More advanced scheduling should be introduced only when justified by benchmarks.

---

# 14. Match Collection

The match collector converts verified candidates into public match objects.

Public representation:

```c
typedef struct tbs_match_t {
    uint32_t pattern_id;
    uint32_t region_id;

    size_t offset;

    const void *user_data;
} tbs_match_t;
```

## 14.1. Match buffer

```c
typedef struct tbs_match_buffer_t {
    tbs_match_t *data;

    size_t count;
    size_t capacity;
} tbs_match_buffer_t;
```

The buffer accumulates results until it reaches its delivery threshold.

It is reused during scanning.

## 14.2. Match creation

When a candidate is verified:

1. Identify its original pattern.
2. Identify its associated region.
3. Record the region-relative offset.
4. Attach the pattern's `user_data`.
5. Append the result to the match buffer.

## 14.3. Batch delivery

When the buffer reaches its configured capacity:

1. Invoke the callback.
2. Pass the current match array.
3. Process the callback action.
4. Reset the buffer for reuse.

A final partial batch should be delivered when scanning completes normally.

The match pointer is valid only during the callback.

---

# 15. Scan Context and Execution State

Every scanning operation should have its own temporary execution context.

```c
typedef struct tbs_scan_context_t {
    tbs_target_t *target;

    tbs_callback_t callback;
    void *user_data;

    tbs_match_buffer_t matches;

    int stopped;
} tbs_scan_context_t;
```

This separates temporary execution state from immutable target data.

The context may later grow to contain:

- Scheduler state.
- Worker state.
- Temporary candidate buffers.
- Execution counters.
- Cancellation state.

It should not become a global object shared between unrelated scans.

---

# 16. Memory Management

Memory ownership must remain explicit.

| Resource | Owner |
|---|---|
| Scanner | TBS |
| Target | TBS |
| Compiled pattern bytes | TBS |
| Pattern optimization metadata | TBS |
| Copied region descriptors | TBS |
| Region buffers | User |
| Pattern `user_data` | User |
| Scan `user_data` | User |
| Match buffers | TBS |
| Temporary execution buffers | TBS |

## 16.1. Allocation strategy

Major allocations should happen during:

- Scanner creation.
- Target creation.
- Scan context initialization.

The hot scanning loop should avoid dynamic allocation.

## 16.2. Buffer reuse

Temporary buffers should be reused wherever possible.

Examples:

- Match buffers.
- Candidate buffers.
- Worker-local buffers.
- Temporary filtering storage.

## 16.3. Allocation failure

Every allocation must be checked.

Partial target creation must release all resources allocated before the failure.

No partially initialized object should escape through the public API.

## 16.4. Alignment

SIMD-oriented allocations may benefit from alignment.

However, the public API must not require user buffers to be aligned unless explicitly documented.

The engine must support unaligned region pointers.

---

# 17. Concurrency Architecture

The initial implementation should prioritize correctness and serial performance.

However, internal state should be separated in a way that permits future concurrency.

Conceptually:

```text
                  IMMUTABLE TARGET
                          |
                          v
                     SCAN CONTEXT
                          |
             +------------+------------+
             |            |            |
             v            v            v
          WORKER 0     WORKER 1     WORKER 2
             |            |            |
             v            v            v
         BUFFER 0     BUFFER 1     BUFFER 2
             |            |            |
             +------------+------------+
                          |
                          v
                    RESULT DELIVERY
```

## 17.1. Initial execution model

Version one:

- Serial scanning.
- One scan context per operation.
- Reusable temporary buffers.
- No public thread-pool configuration.

## 17.2. Future parallel execution

Future versions may introduce:

- Region-level parallelism.
- Task-level parallelism.
- Worker-local match buffers.
- Work distribution.
- Coordinated cancellation.

## 17.3. Thread safety

The following properties should be targeted:

- Immutable targets can be shared between independent scans.
- Each scan owns its temporary state.
- Region memory must not be modified during scanning.
- Callback synchronization must be explicitly defined.
- Scanner destruction must not occur while its targets remain alive.

Concurrent scanning should not be advertised until the implementation satisfies these requirements.

---

# 18. Error Handling

The public status model:

```c
typedef enum tbs_status_t {
    tbs_status_success = 0,
    tbs_status_invalid_argument,
    tbs_status_invalid_pattern,
    tbs_status_out_of_memory,
    tbs_status_unsupported_backend,
    tbs_status_internal_error
} tbs_status_t;
```

Internal modules should return consistent status codes.

Errors should be propagated to the public API without exposing internal implementation details.

Important rules:

- Invalid arguments must be rejected.
- Invalid signatures must fail target creation.
- Unsupported backends must fail scanner creation.
- Allocation failures must be reported.
- Callback-requested stopping is not an error.
- Partial execution must not be reported as normal completion if an internal error occurred.

---

# 19. Scan Execution Pipeline

The complete internal scan pipeline:

```text
                 tbs_target_scan()
                         |
                         v
                  CREATE CONTEXT
                         |
                         v
                  INITIALIZE BUFFER
                         |
                         v
                  BUILD SCAN TASKS
                         |
                         v
                  SELECT EXECUTION
                         |
                         v
                  PROCESS TASKS
                         |
                         v
                    FILTERING
                         |
                         v
                   CANDIDATES
                         |
                         v
                   VERIFICATION
                         |
                         v
                  MATCH COLLECTION
                         |
                         v
                   BUFFER CHECK
                         |
              +----------+----------+
              |                     |
           NOT FULL                FULL
              |                     |
              |                     v
              |                  CALLBACK
              |                     |
              |                     v
              |               CHECK ACTION
              |                     |
              +----------+----------+
                         |
                         v
                  NEXT CANDIDATE
                         |
                         v
                    NEXT TASK
                         |
                         v
                 FINAL BATCH FLUSH
                         |
                         v
                 DESTROY CONTEXT
                         |
                         v
                    RETURN STATUS
```

---

# 20. Testing Strategy

Testing must cover both functionality and backend equivalence.

## 20.1. Parser tests

Test:

- Hexadecimal tokens.
- Single-byte wildcards.
- Double-byte wildcards.
- Binary tokens.
- Partial-bit wildcards.
- Invalid syntax.
- Empty signatures.
- Long signatures.

## 20.2. Pattern tests

Test:

- Single patterns.
- Multiple patterns.
- Duplicate signatures.
- Different signature lengths.
- Fully wildcard signatures.
- Masked signatures.

## 20.3. Region tests

Test:

- Single regions.
- Multiple regions.
- Shared regions.
- Empty regions.
- Regions smaller than patterns.
- Matches at region boundaries.
- No cross-region matches.

## 20.4. Match tests

Test:

- Multiple matches.
- Overlapping matches.
- Pattern identifiers.
- Region identifiers.
- Region-relative offsets.
- User metadata.
- Batch boundaries.
- Callback stop behavior.

## 20.5. Backend equivalence

Every available backend must be tested against the scalar reference.

The comparison must include the complete set of results, not merely the total number of matches.

## 20.6. Memory safety

Use:

- AddressSanitizer.
- UndefinedBehaviorSanitizer.
- MemorySanitizer where supported.
- Valgrind where appropriate.

Test boundary conditions and malformed inputs extensively.

---

# 21. Benchmarking Strategy

Performance must be measured across representative workloads.

## 21.1. Workload dimensions

| Dimension | Test cases |
|---|---|
| Pattern count | 1, 10, 100, 1,000+ |
| Region count | 1, 10, 100+ |
| Region size | Small, medium, large |
| Pattern length | Short, medium, long |
| Mask density | Fully fixed, partially masked, mostly wildcard |
| Match density | No matches, sparse, frequent |
| Backend | Scalar, SSE4.2, AVX2, AVX-512 |

## 21.2. Metrics

Measure:

- Compilation time.
- Scan time.
- Throughput.
- Memory consumption.
- Candidate count.
- Full verification count.
- Match delivery overhead.
- Backend efficiency.

## 21.3. Benchmark principles

Benchmarks should:

- Use repeatable datasets.
- Separate target compilation from scanning.
- Include warm and cold memory scenarios.
- Avoid measuring only best-case inputs.
- Report the number of matches.
- Compare identical workloads across backends.

The primary objective is to optimize realistic multi-pattern, multi-region workloads.

---

# 22. Implementation Roadmap

## Phase 1 — Core

- Internal type definitions.
- Scanner lifecycle.
- Target lifecycle.
- Memory ownership.
- Region descriptors.

**Deliverable:** Stable internal foundation.

## Phase 2 — Pattern Compiler

- Signature tokenizer.
- Hexadecimal parsing.
- Binary parsing.
- Wildcard handling.
- Value/mask conversion.
- Pattern validation.
- Pattern classification.

**Deliverable:** Functional target compilation.

## Phase 3 — Scalar Engine

- Task generation.
- Region iteration.
- Candidate verification.
- Match collection.
- Batched callbacks.

**Deliverable:** Complete functional scanning engine.

## Phase 4 — Filtering

- Anchor selection.
- Candidate filtering.
- Pattern grouping.
- Multi-pattern optimizations.

**Deliverable:** Reduced verification workload.

## Phase 5 — SIMD

- SSE4.2 backend.
- AVX2 backend.
- AVX-512 backend.
- Runtime dispatch.
- Backend equivalence testing.

**Deliverable:** CPU-adaptive scanning.

## Phase 6 — Advanced Execution

- Improved scheduling.
- Reusable execution contexts.
- Parallel execution.
- Worker-local result buffers.

**Deliverable:** Scalable execution architecture.

## Phase 7 — Stabilization

- Stress testing.
- Performance regression tests.
- Memory safety.
- Documentation.
- API compatibility.
- Release preparation.

**Deliverable:** Stable production-ready implementation.

---

# 23. Technical Design Constraints

The following constraints should guide every implementation decision.

1. Internal optimization must preserve original pattern identifiers.
2. Region boundaries must never be crossed.
3. Compiled targets must not depend on original signature string storage.
4. Region memory remains caller-owned.
5. Pattern metadata remains caller-owned.
6. Pattern compilation must finish before scanning begins.
7. The scan hot path should avoid unnecessary allocation.
8. SIMD implementations must preserve scalar semantics.
9. CPU feature detection must account for operating-system support.
10. Match offsets must always be region-relative.
11. Overlapping matches should be supported.
12. Callback result ordering should remain unspecified unless explicitly guaranteed.
13. Callback stop behavior must be defined consistently.
14. Public identifiers must not overflow their declared types.
15. Internal execution structures must remain private.

---

# 24. Final Technical Architecture

```text
                  THUNDER BYTE SCANNER
                           |
                           v
                      PUBLIC API
                           |
               +-----------+-----------+
               |                       |
            SCANNER                  TARGET
               |                       |
          CPU DETECTION           PATTERN COMPILER
               |                       |
          BACKEND DISPATCH         PARSER
               |                       |
          BACKEND OPS             NORMALIZER
               |                       |
          +----+----+              CLASSIFIER
          |    |    |                  |
       SCALAR SSE AVX             EXECUTION PLANNER
                    |                  |
                 AVX-512               |
                    |                  |
                    +--------+---------+
                             |
                             v
                      EXECUTION ENGINE
                             |
                   +---------+---------+
                   |                   |
              TASK SCHEDULER       PATTERN GROUPS
                   |                   |
                   +---------+---------+
                             |
                             v
                          FILTER
                             |
                             v
                        CANDIDATES
                             |
                             v
                        VERIFICATION
                             |
                             v
                       MATCH COLLECTOR
                             |
                             v
                        MATCH BUFFER
                             |
                             v
                          CALLBACK
```

---

# 25. Engineering Definition

Thunder Byte Scanner is implemented as a modular C scanning engine with a compilation-oriented target model.

Its internal architecture transforms textual signatures into normalized masked patterns, classifies and organizes those patterns, prepares execution metadata, and evaluates them against their associated memory regions.

The execution engine combines filtering, candidate verification, backend-specific processing, and batched result delivery.

The scalar implementation establishes correctness, while optimized backends provide hardware-specific execution capabilities.

The internal architecture is designed to support future improvements in multi-pattern optimization, scheduling, and parallel execution without changing the fundamental public model.

## Engineering principle

> Keep the public model simple. Keep the internal engine specialized. Preserve correctness across every optimization.