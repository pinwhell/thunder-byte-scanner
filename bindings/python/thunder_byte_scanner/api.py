"""Pythonic RAII wrappers around the Thunder Byte Scanner C API."""

from __future__ import annotations

import ctypes
import weakref
from collections.abc import Callable, Sequence
from dataclasses import dataclass
from enum import IntEnum
from typing import Any, Union

from ._native import (
    TBS_CALLBACK,
    TbsMatch,
    TbsPattern,
    TbsRegion,
    get_lib,
)

BufferLike = Union[bytes, bytearray, memoryview]


class Status(IntEnum):
    SUCCESS = 0
    INVALID_ARGUMENT = 1
    INVALID_PATTERN = 2
    OUT_OF_MEMORY = 3
    UNSUPPORTED_BACKEND = 4
    INTERNAL_ERROR = 5


class Backend(IntEnum):
    AUTO = 0
    SCALAR = 1
    SSE42 = 2
    AVX2 = 3
    AVX512 = 4


class Action(IntEnum):
    CONTINUE = 0
    STOP = 1


class TbsError(RuntimeError):
    """Exception raised when a Thunder Byte Scanner C API call fails."""

    def __init__(self, status: Status, message: str | None = None) -> None:
        self.status = status
        detail = message or status_string(status)
        super().__init__(f"{detail} (status={status.name})")


def status_string(status: Status | int) -> str:
    lib = get_lib()
    raw = lib.tbs_status_string(int(status))
    return raw.decode("utf-8", errors="replace") if raw else "unknown status"


def backend_string(backend: Backend | int) -> str:
    lib = get_lib()
    raw = lib.tbs_backend_string(int(backend))
    return raw.decode("utf-8", errors="replace") if raw else "unknown"


def is_backend_supported(backend: Backend | int) -> bool:
    lib = get_lib()
    return bool(lib.tbs_backend_is_supported(int(backend)))


@dataclass(frozen=True)
class Pattern:
    """Signature and associated memory regions to search."""

    signature: str
    regions: Sequence[BufferLike]
    user_data: Any = None


@dataclass(frozen=True)
class Match:
    """A verified pattern match within a region."""

    pattern_id: int
    region_id: int
    offset: int
    user_data: Any = None


def _pin_buffer(buf: BufferLike) -> tuple[int, int, Any]:
    if isinstance(buf, bytes):
        size = len(buf)
        if size == 0:
            return 0, 0, None
        c_ptr = ctypes.c_char_p(buf)
        addr = ctypes.cast(c_ptr, ctypes.c_void_p).value or 0
        return addr, size, (buf, c_ptr)

    mv = memoryview(buf)
    if mv.ndim != 1 or mv.format != "B" or not mv.c_contiguous:
        if mv.c_contiguous:
            try:
                casted = mv.cast("B")
                mv.release()
                mv = casted
            except TypeError:
                raw = mv.tobytes()
                mv.release()
                return _pin_buffer(raw)
        else:
            raw = mv.tobytes()
            mv.release()
            return _pin_buffer(raw)

    size = mv.nbytes
    if size == 0:
        mv.release()
        return 0, 0, None

    if mv.readonly:
        raw = mv.tobytes()
        mv.release()
        return _pin_buffer(raw)

    c_arr = (ctypes.c_ubyte * size).from_buffer(mv)
    addr = ctypes.addressof(c_arr)
    return addr, size, (mv, c_arr)


def _release_pins(pins: list[Any]) -> None:
    for item in pins:
        if isinstance(item, tuple) and item and isinstance(item[0], memoryview):
            try:
                item[0].release()
            except Exception:
                pass
    pins.clear()


class Target:
    """Compiled, reusable multi-pattern scanning target."""

    def __init__(
        self,
        scanner: Scanner,
        patterns: Sequence[Pattern],
    ) -> None:
        self._handle: int | None = None
        self._scanner: Scanner | None = scanner
        self._pinned_buffers: list[Any] = []
        self._pattern_user_data: list[Any] = []

        if scanner.closed:
            raise ValueError("Cannot compile a target from a closed Scanner")
        if not patterns:
            raise TbsError(Status.INVALID_ARGUMENT, "patterns must not be empty")

        lib = get_lib()
        pattern_count = len(patterns)
        c_patterns = (TbsPattern * pattern_count)()
        keepalive: list[Any] = []

        try:
            for idx, pat in enumerate(patterns):
                if not isinstance(pat.signature, str):
                    raise TypeError("Pattern.signature must be a str")
                if "\x00" in pat.signature:
                    raise TbsError(
                        Status.INVALID_PATTERN,
                        "Pattern signature must not contain embedded NUL bytes",
                    )
                if not pat.regions:
                    raise TbsError(
                        Status.INVALID_ARGUMENT,
                        "Pattern.regions must not be empty",
                    )

                sig_bytes = pat.signature.encode("utf-8")
                keepalive.append(sig_bytes)

                reg_count = len(pat.regions)
                c_regs = (TbsRegion * reg_count)()
                keepalive.append(c_regs)

                for r_idx, reg_buf in enumerate(pat.regions):
                    addr, size, pin = _pin_buffer(reg_buf)
                    if pin is not None:
                        self._pinned_buffers.append(pin)
                    c_regs[r_idx].data = addr
                    c_regs[r_idx].size = size

                c_patterns[idx].signature = sig_bytes
                c_patterns[idx].regions = c_regs
                c_patterns[idx].region_count = reg_count
                c_patterns[idx].user_data = None
                self._pattern_user_data.append(pat.user_data)

            out_ptr = ctypes.c_void_p()
            status_val = lib.tbs_target_create(
                scanner._require_handle(),
                c_patterns,
                pattern_count,
                ctypes.byref(out_ptr),
            )
            status = Status(status_val)
            if status != Status.SUCCESS:
                raise TbsError(status)

            self._handle = out_ptr.value
            scanner._register_target(self)
        except BaseException:
            _release_pins(self._pinned_buffers)
            raise

    @property
    def closed(self) -> bool:
        return self._handle is None

    def close(self) -> None:
        if self._handle is not None:
            lib = get_lib()
            lib.tbs_target_destroy(self._handle)
            self._handle = None
        _release_pins(self._pinned_buffers)
        self._scanner = None

    def __enter__(self) -> Target:
        return self

    def __exit__(self, exc_type: Any, exc: Any, tb: Any) -> None:
        self.close()

    def __del__(self) -> None:
        self.close()

    def _require_handle(self) -> int:
        if self._handle is None:
            raise ValueError("Target is closed")
        if self._scanner is None or self._scanner.closed:
            raise ValueError("Parent Scanner is closed")
        return self._handle

    def scan(
        self,
        callback: Callable[[list[Match]], Action | int | None],
    ) -> None:
        """Scan all patterns and invoke `callback` with batches of Match objects."""
        handle = self._require_handle()
        lib = get_lib()
        callback_exc: BaseException | None = None
        user_data_table = self._pattern_user_data

        def _trampoline(
            matches_ptr: Any,
            match_count: int,
            _ud: int | None,
        ) -> int:
            nonlocal callback_exc
            try:
                batch = [
                    Match(
                        pattern_id=matches_ptr[i].pattern_id,
                        region_id=matches_ptr[i].region_id,
                        offset=matches_ptr[i].offset,
                        user_data=user_data_table[matches_ptr[i].pattern_id],
                    )
                    for i in range(match_count)
                ]
                res = callback(batch)
                if res is None:
                    return int(Action.CONTINUE)
                return int(Action.STOP if int(res) != int(Action.CONTINUE) else Action.CONTINUE)
            except BaseException as exc:
                callback_exc = exc
                return int(Action.STOP)

        c_cb = TBS_CALLBACK(_trampoline)
        status_val = lib.tbs_target_scan(handle, c_cb, None)

        if callback_exc is not None:
            raise callback_exc

        status = Status(status_val)
        if status != Status.SUCCESS:
            raise TbsError(status)

    def scan_each(
        self,
        callback: Callable[[Match], Action | int | None],
    ) -> None:
        """Scan all patterns and invoke `callback` once per Match."""

        def _batch_cb(batch: list[Match]) -> Action:
            for m in batch:
                res = callback(m)
                if res is not None and int(res) != int(Action.CONTINUE):
                    return Action.STOP
            return Action.CONTINUE

        self.scan(_batch_cb)

    def scan_all(self) -> list[Match]:
        """Scan and return all matches as a list."""
        results: list[Match] = []
        self.scan(results.extend)
        return results


class Scanner:
    """Scanning environment encapsulating CPU detection and backend dispatch."""

    def __init__(self, backend: Backend | int = Backend.AUTO) -> None:
        self._handle: int | None = None
        self._targets: weakref.WeakSet[Target] = weakref.WeakSet()

        lib = get_lib()
        requested = Backend(backend)
        ptr = lib.tbs_create(int(requested))
        if not ptr:
            if not is_backend_supported(requested):
                raise TbsError(
                    Status.UNSUPPORTED_BACKEND,
                    f"Backend '{backend_string(requested)}' is not supported on this host",
                )
            raise TbsError(Status.OUT_OF_MEMORY, "Failed to allocate scanner")
        self._handle = ptr

    @property
    def closed(self) -> bool:
        return self._handle is None

    @property
    def backend(self) -> Backend:
        handle = self._require_handle()
        lib = get_lib()
        return Backend(lib.tbs_scanner_backend(handle))

    def _require_handle(self) -> int:
        if self._handle is None:
            raise ValueError("Scanner is closed")
        return self._handle

    def _register_target(self, target: Target) -> None:
        self._targets.add(target)

    def compile(self, patterns: Sequence[Pattern]) -> Target:
        """Compile `patterns` into a reusable Target bound to this Scanner."""
        return Target(self, patterns)

    def close(self) -> None:
        for tgt in list(self._targets):
            tgt.close()
        self._targets.clear()
        if self._handle is not None:
            lib = get_lib()
            lib.tbs_destroy(self._handle)
            self._handle = None

    def __enter__(self) -> Scanner:
        return self

    def __exit__(self, exc_type: Any, exc: Any, tb: Any) -> None:
        self.close()

    def __del__(self) -> None:
        self.close()
