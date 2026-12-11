"""Low-level ctypes bindings and shared library loader for TBS."""

from __future__ import annotations

import ctypes
import ctypes.util
import os
import sys
from pathlib import Path


class TbsRegion(ctypes.Structure):
    _fields_ = [
        ("data", ctypes.c_void_p),
        ("size", ctypes.c_size_t),
    ]


class TbsPattern(ctypes.Structure):
    _fields_ = [
        ("signature", ctypes.c_char_p),
        ("regions", ctypes.POINTER(TbsRegion)),
        ("region_count", ctypes.c_size_t),
        ("user_data", ctypes.c_void_p),
    ]


class TbsMatch(ctypes.Structure):
    _fields_ = [
        ("pattern_id", ctypes.c_uint32),
        ("region_id", ctypes.c_uint32),
        ("offset", ctypes.c_size_t),
        ("user_data", ctypes.c_void_p),
    ]


TBS_CALLBACK = ctypes.CFUNCTYPE(
    ctypes.c_int,
    ctypes.POINTER(TbsMatch),
    ctypes.c_size_t,
    ctypes.c_void_p,
)


def _platform_lib_names() -> list[str]:
    if sys.platform.startswith("win"):
        return ["thunder_byte_scanner.dll"]
    if sys.platform == "darwin":
        return ["libthunder_byte_scanner.dylib"]
    return ["libthunder_byte_scanner.so"]


def _candidate_library_paths() -> list[Path]:
    names = _platform_lib_names()
    candidates: list[Path] = []

    env_path = os.environ.get("THUNDER_BYTE_SCANNER_LIB")
    if env_path:
        candidates.append(Path(env_path))

    pkg_dir = Path(__file__).resolve().parent
    repo_root = pkg_dir.parent.parent.parent
    build_dirs = [
        pkg_dir,
        repo_root / "build" / "Release",
        repo_root / "build" / "RelWithDebInfo",
        repo_root / "build" / "Debug",
        repo_root / "build",
    ]

    for directory in build_dirs:
        for name in names:
            candidates.append(directory / name)

    return candidates


def _load_library() -> ctypes.CDLL:
    for path in _candidate_library_paths():
        if path.is_file():
            return ctypes.CDLL(str(path))

    found = ctypes.util.find_library("thunder_byte_scanner")
    if found:
        return ctypes.CDLL(found)

    searched = ", ".join(str(p) for p in _candidate_library_paths())
    raise FileNotFoundError(
        "Could not locate Thunder Byte Scanner shared library. "
        "Build the CMake 'tbs_shared' target or set THUNDER_BYTE_SCANNER_LIB. "
        f"Searched: {searched}"
    )


def _bind_functions(lib: ctypes.CDLL) -> ctypes.CDLL:
    lib.tbs_create.argtypes = [ctypes.c_int]
    lib.tbs_create.restype = ctypes.c_void_p

    lib.tbs_destroy.argtypes = [ctypes.c_void_p]
    lib.tbs_destroy.restype = None

    lib.tbs_target_create.argtypes = [
        ctypes.c_void_p,
        ctypes.POINTER(TbsPattern),
        ctypes.c_size_t,
        ctypes.POINTER(ctypes.c_void_p),
    ]
    lib.tbs_target_create.restype = ctypes.c_int

    lib.tbs_target_destroy.argtypes = [ctypes.c_void_p]
    lib.tbs_target_destroy.restype = None

    lib.tbs_target_scan.argtypes = [
        ctypes.c_void_p,
        TBS_CALLBACK,
        ctypes.c_void_p,
    ]
    lib.tbs_target_scan.restype = ctypes.c_int

    lib.tbs_status_string.argtypes = [ctypes.c_int]
    lib.tbs_status_string.restype = ctypes.c_char_p

    lib.tbs_scanner_backend.argtypes = [ctypes.c_void_p]
    lib.tbs_scanner_backend.restype = ctypes.c_int

    lib.tbs_backend_string.argtypes = [ctypes.c_int]
    lib.tbs_backend_string.restype = ctypes.c_char_p

    lib.tbs_backend_is_supported.argtypes = [ctypes.c_int]
    lib.tbs_backend_is_supported.restype = ctypes.c_int

    return lib


_LIB: ctypes.CDLL | None = None


def get_lib() -> ctypes.CDLL:
    global _LIB
    if _LIB is None:
        _LIB = _bind_functions(_load_library())
    return _LIB
