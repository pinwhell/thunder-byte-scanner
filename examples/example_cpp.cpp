#include "thunder_byte_scanner.hpp"

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace {

struct signature_info {
    const char *name;
    std::uint32_t database_id;
};

constexpr std::array<std::uint8_t, 18> main_text = {
    0x90, 0x90, 0x90,
    0x48, 0x8b, 0x11, 0x22, 0x89, 0xff,
    0x90, 0x90,
    0x40, 0x53, 0x48, 0x83, 0xec, 0x20,
    0x90
};

constexpr std::array<std::uint8_t, 10> plugin_text = {
    0x90, 0x90,
    0x40, 0x53, 0x48, 0x83, 0xec, 0x10,
    0x90, 0x90
};

constexpr std::array<std::uint8_t, 9> plugin_data = {
    0x00, 0x00,
    0x48, 0x45, 0x4c, 0x4c, 0x4f,
    0x00, 0x00
};

} // namespace

int main() {
    auto scanner = tbs::scanner::create(tbs::backend::auto_select);
    if (!scanner) {
        std::fprintf(stderr, "failed to create scanner\n");
        return EXIT_FAILURE;
    }

    const tbs::region main_regions[] = { tbs::make_region(main_text) };
    const std::vector<tbs::region> shared_regions = {
        tbs::make_region(main_text),
        tbs::make_region(plugin_text)
    };
    const tbs::region data_region = tbs::make_region(plugin_data);

    const signature_info info_main{"main_function", 1001};
    const signature_info info_shared{"shared_instruction", 1002};
    const signature_info info_data{"plugin_string", 1003};

    tbs::target target;
    tbs::status st = tbs::target::create(
        scanner,
        {
            tbs::pattern{"48 8b ?? ?? 89 ff", main_regions, &info_main},
            tbs::pattern{"40 53 48 83 ec ?", shared_regions, &info_shared},
            tbs::pattern{
                "b'01001000 b'01000??? b'01001100 b'01001100 b'01001111",
                data_region,
                &info_data
            }
        },
        target
    );

    if (st != tbs::status::success) {
        std::fprintf(stderr, "failed to create target: %s\n", tbs::status_string(st));
        return EXIT_FAILURE;
    }

    st = target.scan_each([](const tbs::match &m) {
        const auto *info = tbs::user_data_as<signature_info>(m);
        std::printf(
            "[match] %-20s pattern=%u region=%u offset=0x%zx database_id=%u\n",
            info->name,
            m.pattern_id,
            m.region_id,
            m.offset,
            info->database_id
        );
    });

    if (st != tbs::status::success) {
        std::fprintf(stderr, "scan failed: %s\n", tbs::status_string(st));
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
