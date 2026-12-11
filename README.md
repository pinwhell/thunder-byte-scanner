# Thunder Byte Scanner (TBS)

Thunder Byte Scanner (TBS) is a C11 multi-pattern, multi-region masked memory scanning engine with runtime CPU feature detection and Scalar, SSE4.2, AVX2, and AVX-512 execution backends.

## Features

- **C11, C++17, Rust & Python APIs**: Core C11 API in [thunder_byte_scanner.h](include/thunder_byte_scanner.h), header-only RAII C++17 bindings in [thunder_byte_scanner.hpp](include/thunder_byte_scanner.hpp), Rust crate in [bindings/rust](bindings/rust/Cargo.toml), and Python `ctypes` bindings in [bindings/python](bindings/python/pyproject.toml).
- **Unified multi-pattern targets**: Compile multiple signatures and per-pattern region arrays into a single reusable `tbs_target_t` (`tbs::target`).
- **Flexible pattern syntax**:
  - Hexadecimal bytes: `48 8b 89 ff`
  - Full-byte wildcards: `?` or `??`
  - Binary & partial-bit masks: `b'01001000 b'01000???`
- **CPU-adaptive backends**: `tbs_backend_auto`, `tbs_backend_scalar`, `tbs_backend_sse42`, `tbs_backend_avx2`, and `tbs_backend_avx512` with CPUID + XCR0 OS-support checks.
- **Zero-allocation hot loop & batched callbacks**: Stack-buffered candidate filtering and batched `tbs_match_t` delivery with early-stop support (`tbs_stop`).

## Building

```sh
cmake -B build
cmake --build build
ctest --test-dir build --output-on-failure
```
