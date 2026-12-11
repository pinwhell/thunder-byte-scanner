import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))

from thunder_byte_scanner import (
    Action,
    Backend,
    Pattern,
    Scanner,
    Status,
    TbsError,
    backend_string,
    is_backend_supported,
    status_string,
)


class TestThunderByteScanner(unittest.TestCase):
    def test_example_and_metadata(self) -> None:
        main_text = bytes([
            0x90, 0x90, 0x90,
            0x48, 0x8B, 0x11, 0x22, 0x89, 0xFF,
            0x90, 0x90,
            0x40, 0x53, 0x48, 0x83, 0xEC, 0x20,
            0x90,
        ])
        plugin_text = bytes([
            0x90, 0x90,
            0x40, 0x53, 0x48, 0x83, 0xEC, 0x10,
            0x90, 0x90,
        ])
        plugin_data = bytes([
            0x00, 0x00,
            0x48, 0x45, 0x4C, 0x4C, 0x4F,
            0x00, 0x00,
        ])

        with Scanner(Backend.AUTO) as scanner:
            self.assertNotEqual(scanner.backend, Backend.AUTO)
            self.assertTrue(is_backend_supported(Backend.SCALAR))

            with scanner.compile([
                Pattern("48 8b ?? ?? 89 ff", [main_text], ("main", 1001)),
                Pattern("40 53 48 83 ec ?", [main_text, plugin_text], ("shared", 1002)),
                Pattern(
                    "b'01001000 b'01000??? b'01001100 b'01001100 b'01001111",
                    [plugin_data],
                    ("plugin", 1003),
                ),
            ]) as target:
                matches = sorted(
                    target.scan_all(),
                    key=lambda m: (m.pattern_id, m.region_id, m.offset),
                )

                self.assertEqual(len(matches), 4)
                self.assertEqual((matches[0].pattern_id, matches[0].region_id, matches[0].offset, matches[0].user_data), (0, 0, 3, ("main", 1001)))
                self.assertEqual((matches[1].pattern_id, matches[1].region_id, matches[1].offset, matches[1].user_data), (1, 0, 11, ("shared", 1002)))
                self.assertEqual((matches[2].pattern_id, matches[2].region_id, matches[2].offset, matches[2].user_data), (1, 1, 2, ("shared", 1002)))
                self.assertEqual((matches[3].pattern_id, matches[3].region_id, matches[3].offset, matches[3].user_data), (2, 0, 2, ("plugin", 1003)))

    def test_embedded_null_bytes_and_bytearray(self) -> None:
        buf_bytes = b"\x00\x00\xaa\xbb\x00\xcc\x00"
        buf_ba = bytearray(b"\x11\x00\xaa\xbb\x00\xcc\x22")
        buf_mv = memoryview(buf_bytes)[1:]

        with Scanner(Backend.AUTO) as scanner:
            with scanner.compile([
                Pattern("aa bb 00 cc", [b"", buf_bytes, buf_ba, buf_mv]),
            ]) as target:
                matches = sorted(
                    target.scan_all(),
                    key=lambda m: (m.region_id, m.offset),
                )
                self.assertEqual(
                    [(m.region_id, m.offset, m.user_data) for m in matches],
                    [(1, 2, None), (2, 2, None), (3, 1, None)],
                )

    def test_overlapping_and_stop(self) -> None:
        data = b"\x41" * 300
        with Scanner(Backend.SCALAR) as scanner:
            with scanner.compile([Pattern("41 41", [data])]) as target:
                self.assertEqual(len(target.scan_all()), 299)

                seen = 0

                def on_match(_match) -> Action:
                    nonlocal seen
                    seen += 1
                    return Action.STOP if seen >= 5 else Action.CONTINUE

                target.scan_each(on_match)
                self.assertEqual(seen, 5)

    def test_errors_and_backends(self) -> None:
        self.assertTrue(status_string(Status.SUCCESS))
        self.assertTrue(backend_string(Backend.AVX2))

        with Scanner(Backend.AUTO) as scanner:
            with self.assertRaises(TbsError) as ctx:
                scanner.compile([])
            self.assertEqual(ctx.exception.status, Status.INVALID_ARGUMENT)

            with self.assertRaises(TbsError) as ctx:
                scanner.compile([Pattern("zz", [b"\x01\x02"])])
            self.assertEqual(ctx.exception.status, Status.INVALID_PATTERN)

            with self.assertRaises(TbsError) as ctx:
                scanner.compile([Pattern("48\x008b", [b"\x01\x02"])])
            self.assertEqual(ctx.exception.status, Status.INVALID_PATTERN)

            with self.assertRaises(TbsError) as ctx:
                scanner.compile([Pattern("01", [])])
            self.assertEqual(ctx.exception.status, Status.INVALID_ARGUMENT)

        for backend in (Backend.SCALAR, Backend.SSE42, Backend.AVX2, Backend.AVX512):
            if is_backend_supported(backend):
                with Scanner(backend) as s:
                    self.assertEqual(s.backend, backend)
            else:
                with self.assertRaises(TbsError) as ctx:
                    Scanner(backend)
                self.assertEqual(ctx.exception.status, Status.UNSUPPORTED_BACKEND)

        with self.assertRaises(ValueError):
            Scanner(999)

    def test_callback_exception_propagates(self) -> None:
        with Scanner(Backend.AUTO) as scanner:
            with scanner.compile([Pattern("90", [b"\x90" * 8])]) as target:
                def explode(_batch) -> Action:
                    raise RuntimeError("boom inside callback")

                with self.assertRaisesRegex(RuntimeError, "boom inside callback"):
                    target.scan(explode)

    def test_scanner_close_closes_targets(self) -> None:
        scanner = Scanner(Backend.AUTO)
        target = scanner.compile([Pattern("90", [b"\x90\x90"])])
        scanner.close()
        self.assertTrue(scanner.closed)
        self.assertTrue(target.closed)
        with self.assertRaises(ValueError):
            target.scan_all()


if __name__ == "__main__":
    unittest.main()
