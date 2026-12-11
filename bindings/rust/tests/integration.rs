use thunder_byte_scanner::{Action, Backend, Pattern, Scanner, Status};

#[test]
fn test_example_and_metadata() {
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

    let scanner = Scanner::new(Backend::Auto).expect("auto scanner");
    assert_ne!(scanner.backend(), Backend::Auto);
    assert!(Backend::Scalar.is_supported());

    let r0 = [main_text];
    let r1 = [main_text, plugin_text];
    let r2 = [plugin_data];

    let id0 = 1001u32;
    let id1 = 1002u32;
    let id2 = 1003u32;

    let target = scanner
        .compile(&[
            Pattern::with_user_data("48 8b ?? ?? 89 ff", &r0, &id0),
            Pattern::with_user_data("40 53 48 83 ec ?", &r1, &id1),
            Pattern::with_user_data(
                "b'01001000 b'01000??? b'01001100 b'01001100 b'01001111",
                &r2,
                &id2,
            ),
        ])
        .expect("compile target");

    let mut matches = target.scan_all().expect("scan");
    matches.sort_by_key(|m| (m.pattern_id(), m.region_id(), m.offset()));

    assert_eq!(matches.len(), 4);
    assert_eq!((matches[0].pattern_id(), matches[0].region_id(), matches[0].offset(), matches[0].user_data().copied()), (0, 0, 3, Some(1001)));
    assert_eq!((matches[1].pattern_id(), matches[1].region_id(), matches[1].offset(), matches[1].user_data().copied()), (1, 0, 11, Some(1002)));
    assert_eq!((matches[2].pattern_id(), matches[2].region_id(), matches[2].offset(), matches[2].user_data().copied()), (1, 1, 2, Some(1002)));
    assert_eq!((matches[3].pattern_id(), matches[3].region_id(), matches[3].offset(), matches[3].user_data().copied()), (2, 0, 2, Some(1003)));
}

#[test]
fn test_overlapping_empty_regions_and_stop() {
    let data = [0x41u8; 300];
    let empty: &[u8] = &[];
    let regs = [empty, &data[..]];

    let scanner = Scanner::new(Backend::Scalar).unwrap();
    let target = scanner
        .compile(&[Pattern::new("41 41", &regs)])
        .unwrap();

    let all = target.scan_all().unwrap();
    assert_eq!(all.len(), 299);
    assert_eq!(all[0].region_id(), 1);
    assert_eq!(all[0].offset(), 0);
    assert_eq!(all[298].offset(), 298);
    assert!(all[0].user_data().is_none());

    let mut seen = 0usize;
    target
        .scan_each(|_| {
            seen += 1;
            if seen >= 5 {
                Action::Stop
            } else {
                Action::Continue
            }
        })
        .unwrap();
    assert_eq!(seen, 5);
}

#[test]
fn test_errors_and_backends() {
    let scanner = Scanner::new(Backend::Auto).unwrap();
    let buf = [1u8, 2, 3, 4];
    let regs = [&buf[..]];

    assert_eq!(
        scanner.compile::<()>(&[]).err(),
        Some(Status::InvalidArgument)
    );
    assert_eq!(
        scanner.compile(&[Pattern::new("48\08b", &regs)]).err(),
        Some(Status::InvalidPattern)
    );
    assert_eq!(
        scanner.compile(&[Pattern::new("zz", &regs)]).err(),
        Some(Status::InvalidPattern)
    );
    assert_eq!(
        scanner.compile(&[Pattern::new("01 02", &[])]).err(),
        Some(Status::InvalidArgument)
    );

    for backend in [
        Backend::Scalar,
        Backend::Sse42,
        Backend::Avx2,
        Backend::Avx512,
    ] {
        let res = Scanner::new(backend);
        if backend.is_supported() {
            assert_eq!(res.unwrap().backend(), backend);
        } else {
            assert_eq!(res.err(), Some(Status::UnsupportedBackend));
        }
    }
}

#[test]
fn test_callback_panic_unwinds_safely() {
    let buf = [0x90u8; 16];
    let regs = [&buf[..]];
    let scanner = Scanner::new(Backend::Auto).unwrap();
    let target = scanner.compile(&[Pattern::new("90", &regs)]).unwrap();

    let res = std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| {
        let _ = target.scan(|_| -> Action {
            panic!("boom inside callback");
        });
    }));

    assert!(res.is_err());
}
