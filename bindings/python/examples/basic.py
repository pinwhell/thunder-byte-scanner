from dataclasses import dataclass

from thunder_byte_scanner import Backend, Pattern, Scanner


@dataclass(frozen=True)
class SignatureInfo:
    name: str
    database_id: int


def main() -> None:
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

    patterns = [
        Pattern(
            signature="48 8b ?? ?? 89 ff",
            regions=[main_text],
            user_data=SignatureInfo("main_function", 1001),
        ),
        Pattern(
            signature="40 53 48 83 ec ?",
            regions=[main_text, plugin_text],
            user_data=SignatureInfo("shared_instruction", 1002),
        ),
        Pattern(
            signature="b'01001000 b'01000??? b'01001100 b'01001100 b'01001111",
            regions=[plugin_data],
            user_data=SignatureInfo("plugin_string", 1003),
        ),
    ]

    with Scanner(Backend.AUTO) as scanner:
        with scanner.compile(patterns) as target:
            target.scan_each(
                lambda m: print(
                    f"[match] {m.user_data.name:<20} "
                    f"pattern={m.pattern_id} "
                    f"region={m.region_id} "
                    f"offset=0x{m.offset:x} "
                    f"database_id={m.user_data.database_id}"
                )
            )


if __name__ == "__main__":
    main()
