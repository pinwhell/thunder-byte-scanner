use thunder_byte_scanner::{Action, Backend, Pattern, Scanner};

struct SignatureInfo {
    name: &'static str,
    database_id: u32,
}

fn main() -> Result<(), Box<dyn std::error::Error>> {
    let main_text: &[u8] = &[
        0x90, 0x90, 0x90,
        0x48, 0x8b, 0x11, 0x22, 0x89, 0xff,
        0x90, 0x90,
        0x40, 0x53, 0x48, 0x83, 0xec, 0x20,
        0x90,
    ];

    let plugin_text: &[u8] = &[
        0x90, 0x90,
        0x40, 0x53, 0x48, 0x83, 0xec, 0x10,
        0x90, 0x90,
    ];

    let plugin_data: &[u8] = &[
        0x00, 0x00,
        0x48, 0x45, 0x4c, 0x4c, 0x4f,
        0x00, 0x00,
    ];

    let info_main = SignatureInfo {
        name: "main_function",
        database_id: 1001,
    };
    let info_shared = SignatureInfo {
        name: "shared_instruction",
        database_id: 1002,
    };
    let info_data = SignatureInfo {
        name: "plugin_string",
        database_id: 1003,
    };

    let scanner = Scanner::new(Backend::Auto)?;

    let main_regions = [main_text];
    let shared_regions = [main_text, plugin_text];
    let data_regions = [plugin_data];

    let target = scanner.compile(&[
        Pattern::with_user_data("48 8b ?? ?? 89 ff", &main_regions, &info_main),
        Pattern::with_user_data("40 53 48 83 ec ?", &shared_regions, &info_shared),
        Pattern::with_user_data(
            "b'01001000 b'01000??? b'01001100 b'01001100 b'01001111",
            &data_regions,
            &info_data,
        ),
    ])?;

    target.scan_each(|m| {
        if let Some(info) = m.user_data() {
            println!(
                "[match] {:<20} pattern={} region={} offset=0x{:x} database_id={}",
                info.name,
                m.pattern_id(),
                m.region_id(),
                m.offset(),
                info.database_id
            );
        }
        Action::Continue
    })?;

    Ok(())
}
