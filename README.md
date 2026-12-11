# Thunder Byte Scanner (TBS)

**One scanner. Multiple targets. Multiple patterns. Independent regions. Unified execution.**

Thunder Byte Scanner (TBS) is a modular, compilation-oriented **C11** multi-pattern masked memory scanning engine with runtime CPU feature detection (**Scalar**, **SSE4.2**, **AVX2**, **AVX-512**) and idiomatic bindings for **C++17**, **Rust**, and **Python**.

Rather than scanning memory independently for each signature or merging unrelated buffers, TBS compiles multiple patterns—each with its own region list, identity, and metadata—into a reusable target and coordinates execution across shared and disjoint memory regions.

---

## Table of Contents

- [Features](#features)
- [Architecture & Execution Pipeline](#architecture--execution-pipeline)
- [Signature Syntax](#signature-syntax)
- [Quick Start](#quick-start)
  - [C11](#c11)
  - [C++17](#c17)
  - [Rust](#rust)
  - [Python](#python)
- [SIMD Backends & CPU Detection](#simd-backends--cpu-detection)
- [Building & Testing](#building--testing)
- [Benchmarks](#benchmarks)
- [Project Layout](#project-layout)
- [Ownership & Lifecycle Rules](#ownership--lifecycle-rules)
- [Documentation](#documentation)
- [License](#license)

---

## Features

- **Multi-pattern, per-region targets**: Associate each pattern with its own slice/array of memory regions while preserving `pattern_id`, `region_id`, region-relative `offset`, and caller `user_data`.
- **Strict region isolation**: Matches never span across region boundaries; empty (`size == 0`) or undersized (`size < pattern_length`) regions are skipped cleanly.
- **Unified value/mask model**: Supports hexadecimal bytes, full-byte wildcards (`?`, `??`), and 8-bit binary/partial-bit masks (`b'01001???`) under one normalized representation.
- **Anchor filtering & L2 cache tiling**: Selects optimal 1-byte exact, 2-byte exact, or masked anchors per pattern and tiles shared multi-pattern buffers (`>= 4` tasks on buffers `> 64 KiB`) into `64 KiB` windows.
- **Runtime CPU dispatch**: Detects SSE4.2, AVX2, and AVX-512F/BW via `CPUID` and OS register state (`OSXSAVE` + `XCR0`) outside the scan loop.
- **Zero-allocation scan hot path**: Uses stack-allocated candidate batches (`128` offsets) and reusable match buffers (`128` matches) with batched callback delivery and early stopping (`tbs_stop`).
- **Overlapping matches**: Reports all overlapping occurrences (e.g., `41 41` in `41 41 41 41` matches at offsets `0`, `1`, and `2`).
- **Multi-language API**: Core C11 static/shared library plus RAII C++17 header, zero-dependency Rust crate, and zero-dependency Python `ctypes` package.

---

## Architecture & Execution Pipeline

```text
SCANNER (CPU detection + backend ops)
   |
   v
TARGET (compiled patterns + execution plan)
   |
   +-- PATTERN 0 -----> REGION 0, REGION 1, ...
   +-- PATTERN 1 -----> REGION 0, REGION 1, ...
   +-- PATTERN N -----> REGION 0, ...
```

### Target Compilation (`tbs_target_create`)

1. **Validation**: Checks pointers, counts, `uint32_t` ID representability, and non-`NULL` pointers for nonempty regions.
2. **Parsing**: Tokenizes whitespace-separated hex, wildcard, and binary tokens into `(value, mask)` bytes.
3. **Normalization**: Masks value bits (`value &= mask`) and splits bytes into contiguous `values[]` / `masks[]` arrays for SIMD loading.
4. **Classification & Anchor Selection**: Computes pattern stats (`fixed_bytes`, `wildcard_bytes`, `fixed_bits`, `fully_fixed`, `fully_wildcard`) and picks `WILDCARD`, `MASKED_ANCHOR`, `EXACT_ANCHOR1`, or `EXACT_ANCHOR2`.
5. **Scheduling**: Builds `(pattern_id, region_id, data, size)` tasks and groups tasks sharing the same memory buffer.

### Scan Execution (`tbs_target_scan`)

1. Initializes a per-scan `tbs_scan_context_t` and reusable match buffer (`128` entries).
2. Iterates task groups (tiling into `64 KiB` slices when a shared buffer has `>= 4` tasks and `size > 64 KiB`).
3. Filters candidate start offsets into a `128`-entry stack buffer using the selected backend (`scalar`, `sse42`, `avx2`, or `avx512`), keeping all SIMD loads strictly within region bounds.
4. Verifies every candidate against the normalized `(values, masks)` arrays.
5. Emits `tbs_match_t` entries to the caller callback in batches, stopping immediately if the callback returns `tbs_stop`.

---

## Signature Syntax

Signatures are whitespace-separated token strings (`' '`, `'\t'`, `'\n'`, `'\r'`, `'\v'`, `'\f'`).

| Token | Meaning | Normalized `value` | Normalized `mask` |
|---|---|---:|---:|
| `48` / `8b` / `FF` | Exact hexadecimal byte (2 hex digits, case-insensitive) | `0x48` / `0x8b` / `0xff` | `0xff` |
| `?` or `??` | Full-byte wildcard (matches any byte) | `0x00` | `0x00` |
| `b'01001000` | Exact 8-bit binary token (no closing quote) | `0x48` | `0xff` |
| `b'01001???` | Partial-bit wildcard (`0`, `1`, or `?`, MSB to LSB) | `0x48` | `0xf8` |
| `b'????1010` | Partial-bit wildcard (lower nibble fixed) | `0x0a` | `0x0f` |

Invalid tokens (empty signatures, odd-length hex like `4`, mixed hex wildcards like `4?`, `???`, `0x48`, `B'...`, or binary tokens with length `!= 8` after `b'`) are rejected during `tbs_target_create` with `tbs_status_invalid_pattern`.

---

## Quick Start

### C11

Include [`include/thunder_byte_scanner.h`](include/thunder_byte_scanner.h) and link against `tbs` (see [`examples/example.c`](examples/example.c)):

```c
#include "thunder_byte_scanner.h"
#include <stdio.h>

static tbs_action_t on_matches(const tbs_match_t *matches, size_t count, void *ud) {
    (void)ud;
    for (size_t i = 0; i < count; ++i) {
        printf("pattern=%u region=%u offset=0x%zx\n",
               matches[i].pattern_id, matches[i].region_id, matches[i].offset);
    }
    return tbs_continue;
}

int main(void) {
    static const uint8_t buf[] = { 0x90, 0x48, 0x8b, 0x11, 0x22, 0x89, 0xff };
    const tbs_region_t regions[] = { { buf, sizeof(buf) } };
    const tbs_pattern_t patterns[] = {
        { "48 8b ?? ?? 89 ff", regions, 1, NULL }
    };

    tbs_scanner_t *scanner = tbs_create(tbs_backend_auto);
    tbs_target_t *target = NULL;

    if (tbs_target_create(scanner, patterns, 1, &target) == tbs_status_success) {
        tbs_target_scan(target, on_matches, NULL);
        tbs_target_destroy(target);
    }
    tbs_destroy(scanner);
    return 0;
}
```

### C++17

Include the header-only RAII wrapper [`include/thunder_byte_scanner.hpp`](include/thunder_byte_scanner.hpp) (see [`examples/example_cpp.cpp`](examples/example_cpp.cpp)):

```cpp
#include "thunder_byte_scanner.hpp"
#include <array>
#include <cstdint>
#include <cstdio>

int main() {
    constexpr std::array<std::uint8_t, 7> buf = { 0x90, 0x48, 0x8b, 0x11, 0x22, 0x89, 0xff };
    const tbs::region reg = tbs::make_region(buf);

    auto scanner = tbs::scanner::create(tbs::backend::auto_select);
    tbs::target target;
    if (tbs::target::create(scanner, { tbs::pattern{"48 8b ?? ?? 89 ff", reg} }, target) == tbs::status::success) {
        target.scan_each([](const tbs::match &m) {
            std::printf("pattern=%u region=%u offset=0x%zx\n", m.pattern_id, m.region_id, m.offset);
        });
    }
}
```

### Rust

Add the [`bindings/rust`](bindings/rust/Cargo.toml) crate (`thunder-byte-scanner`). `Target<'a, U>` enforces compile-time borrowing of the `Scanner`, region byte slices, and metadata (see [`bindings/rust/examples/basic.rs`](bindings/rust/examples/basic.rs)):

```rust
use thunder_byte_scanner::{Action, Backend, Pattern, Scanner};

fn main() -> Result<(), Box<dyn std::error::Error>> {
    let buf: &[u8] = &[0x90, 0x48, 0x8b, 0x11, 0x22, 0x89, 0xff];
    let regions = [buf];

    let scanner = Scanner::new(Backend::Auto)?;
    let target = scanner.compile(&[Pattern::new("48 8b ?? ?? 89 ff", &regions)])?;

    target.scan_each(|m| {
        println!("pattern={} region={} offset=0x{:x}", m.pattern_id(), m.region_id(), m.offset());
        Action::Continue
    })?;
    Ok(())
}
```

### Python

Use the `ctypes`-based [`bindings/python`](bindings/python/pyproject.toml) package (`thunder_byte_scanner`), which discovers `thunder_byte_scanner.dll` / `.so` / `.dylib` from `THUNDER_BYTE_SCANNER_LIB`, the package folder, or `build/` (see [`bindings/python/examples/basic.py`](bindings/python/examples/basic.py)):

```python
from thunder_byte_scanner import Backend, Pattern, Scanner

buf = bytes([0x90, 0x48, 0x8B, 0x11, 0x22, 0x89, 0xFF])

with Scanner(Backend.AUTO) as scanner:
    with scanner.compile([Pattern("48 8b ?? ?? 89 ff", [buf])]) as target:
        for m in target.scan_all():
            print(f"pattern={m.pattern_id} region={m.region_id} offset=0x{m.offset:x}")
```

---

## SIMD Backends & CPU Detection

| Backend | Enum (`C` / `C++` / `Rust` / `Python`) | Vector Width | Hardware & OS Requirements |
|---|---|---:|---|
| Auto | `tbs_backend_auto` / `auto_select` / `Auto` / `AUTO` | Highest supported | Selects AVX-512 -> AVX2 -> SSE4.2 -> Scalar |
| Scalar | `tbs_backend_scalar` / `scalar` / `Scalar` / `SCALAR` | 1 byte | Always supported (reference baseline) |
| SSE4.2 | `tbs_backend_sse42` / `sse42` / `Sse42` / `SSE42` | 16 bytes | x86 `CPUID.01H:ECX.SSE4_2[bit 20]` |
| AVX2 | `tbs_backend_avx2` / `avx2` / `Avx2` / `AVX2` | 32 bytes | `AVX` + `AVX2` + `OSXSAVE` + `XCR0[2:1] == 0b11` |
| AVX-512 | `tbs_backend_avx512` / `avx512` / `Avx512` / `AVX512` | 64 bytes | `AVX512F` + `AVX512BW` + `OSXSAVE` + `XCR0[7:5,2:1]` |

Requesting an unsupported backend returns `NULL` from `tbs_create` (or `Status::UnsupportedBackend` / `TbsError` in Rust/Python). Every backend is equivalence-tested against the scalar reference in [`tests/test_simd.c`](tests/test_simd.c).

---

## Building & Testing

### CMake Options

| Option | Default | Description |
|---|---:|---|
| `TBS_BUILD_SHARED` | `ON` | Build `tbs_shared` (`thunder_byte_scanner` DLL/SO/dylib) |
| `TBS_BUILD_TESTS` | `ON` | Build C and C++ test executables |
| `TBS_BUILD_EXAMPLES` | `ON` | Build `tbs_example` and `tbs_example_cpp` |
| `TBS_BUILD_BENCHMARKS` | `ON` | Build benchmark executables |

### Build & Run C/C++ Tests

```sh
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

Examples:

```sh
./build/Release/tbs_example        # Windows: .\build\Release\tbs_example.exe
./build/Release/tbs_example_cpp    # Windows: .\build\Release\tbs_example_cpp.exe
```

### Run Rust Tests & Example

```sh
cd bindings/rust
cargo test
cargo run --example basic
```

### Run Python Tests & Example

Ensure `tbs_shared` is built (`cmake --build build --config Release`), or point `THUNDER_BYTE_SCANNER_LIB` to the shared library:

```sh
python -m unittest discover -s bindings/python/tests -v
PYTHONPATH=bindings/python python bindings/python/examples/basic.py
```

---

## Benchmarks

Run the benchmark suite from `build/Release/`:

```sh
./build/Release/benchmark_single
./build/Release/benchmark_multi
./build/Release/benchmark_regions
./build/Release/benchmark_backends
```

Sample observed output on a Windows x86-64 host (`Release`, AVX2 supported, AVX-512 unsupported):

```text
benchmark_backends (2 patterns x 16 MiB, 5 iterations):
  scalar  : 31.868 ms/scan (1.05 GB/s), matches=20
  sse4.2  :  7.674 ms/scan (4.37 GB/s), matches=20
  avx2    :  8.181 ms/scan (4.10 GB/s), matches=20
  avx512  : unsupported

benchmark_single  (avx2, 1 pattern x 16 MiB):              5.020 ms/scan (3.34 GB/s)
benchmark_multi   (avx2, 100 patterns x 4 MiB):            compile=0.220 ms, scan=29.636 ms
benchmark_regions (avx2, 2 patterns x 100 regions x 64K):  1.357 ms/scan
```

---

## Project Layout

```text
.
├── include/
│   ├── thunder_byte_scanner.h        # Public C11 API
│   └── thunder_byte_scanner.hpp      # Header-only C++17 RAII bindings
├── src/
│   ├── core/                         # Scanner, target, scan entry points, status strings
│   ├── pattern/                      # Tokenizer/parser, normalization, classification, compilation
│   ├── engine/                       # Anchor selection, verification, scheduler, match buffer, engine
│   ├── backend/                      # CPUID/XCR0 detection, dispatch, Scalar/SSE4.2/AVX2/AVX-512
│   ├── memory/                       # Overflow-checked allocators and growable buffers
│   └── internal/                     # Private types, config, internal declarations
├── bindings/
│   ├── rust/                         # Safe Rust crate + sys FFI + CMake build.rs
│   └── python/                       # Python ctypes package + tests + example
├── tests/                            # 9 C test suites + 1 C++ test suite
├── benchmarks/                       # Single, multi-pattern, multi-region, and backend benchmarks
├── examples/                         # C11 and C++17 example programs
├── CMakeLists.txt
├── thunder-byte-scan-architecture.md # System architecture document
├── thunder-byte-scan-spec.md         # Technical implementation specification
└── LICENSE
```

---

## Ownership & Lifecycle Rules

| Resource | Owner | Notes |
|---|---|---|
| `tbs_scanner_t` | TBS | Destroy with `tbs_destroy()` after all targets are destroyed |
| `tbs_target_t` | TBS | Immutable once compiled; reusable across sequential/concurrent scans |
| Compiled bytes & plan | TBS | Original signature strings and descriptor arrays can be freed after `tbs_target_create()` |
| Region buffers & `user_data` | Caller | Must remain valid and unmodified for the lifetime of the target / active scan |
| Match array in callback | TBS | Valid only for the duration of the callback invocation |

---

## Documentation

- [System Architecture](thunder-byte-scan-architecture.md)
- [Technical Architecture & Implementation Specification](thunder-byte-scan-spec.md)

---

## License

The Unlicense (public domain) — see [LICENSE](LICENSE).
