#include "thunder_byte_scanner.hpp"

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <string_view>
#include <vector>

#define TBS_CPP_CHECK(cond)                                                 \
    do {                                                                    \
        if (!(cond)) {                                                      \
            std::fprintf(                                                   \
                stderr,                                                     \
                "CPP CHECK FAILED: %s (%s:%d)\n",                           \
                #cond,                                                      \
                __FILE__,                                                   \
                __LINE__                                                    \
            );                                                              \
            std::abort();                                                   \
        }                                                                   \
    } while (0)

static void test_raii_and_moves() {
    tbs::scanner s1 = tbs::scanner::create(tbs::backend::scalar);
    TBS_CPP_CHECK(s1.valid());
    TBS_CPP_CHECK(s1.backend() == tbs::backend::scalar);

    tbs::scanner s2 = std::move(s1);
    TBS_CPP_CHECK(!s1.valid());
    TBS_CPP_CHECK(s2.valid());

    const std::array<std::uint8_t, 6> buf = {0x48, 0x8b, 0x11, 0x22, 0x89, 0xff};
    const tbs::region reg = tbs::make_region(buf);
    tbs::target t1;
    TBS_CPP_CHECK(
        tbs::target::create(s2, {tbs::pattern{"48 8b ?? ?? 89 ff", reg}}, t1) ==
        tbs::status::success
    );
    TBS_CPP_CHECK(t1.valid());

    tbs::target t2 = std::move(t1);
    TBS_CPP_CHECK(!t1.valid());
    TBS_CPP_CHECK(t2.valid());

    std::vector<tbs::match> hits;
    TBS_CPP_CHECK(t2.scan_all(hits) == tbs::status::success);
    TBS_CPP_CHECK(hits.size() == 1);
    TBS_CPP_CHECK(hits[0].offset == 0);
}

static void test_callbacks_and_containers() {
    auto scanner = tbs::scanner::create(tbs::backend::auto_select);
    TBS_CPP_CHECK(scanner.valid());

    const std::string text = "AAABBBAAABBBAAA";
    const std::vector<std::uint8_t> bin = {0x41, 0x41, 0x41, 0x41};
    const std::vector<tbs::region> text_regs = {tbs::make_region(std::string_view(text))};
    const tbs::region bin_reg = tbs::make_region(bin);

    const int tag_a = 7;
    const int tag_b = 9;
    std::vector<tbs::pattern> pats;
    pats.emplace_back("41 41 41", text_regs, &tag_a);
    pats.emplace_back("41 41", bin_reg, &tag_b);

    tbs::target target;
    TBS_CPP_CHECK(tbs::target::create(scanner, pats, target) == tbs::status::success);

    /* 1. scan with match_span returning void */
    std::size_t total = 0;
    TBS_CPP_CHECK(
        target.scan([&total](tbs::match_span batch) {
            total += batch.size();
        }) == tbs::status::success
    );
    TBS_CPP_CHECK(total == 6); /* 3 in text ("AAA" at 0,6,12) + 3 in bin (0,1,2) */

    /* 2. scan with raw (const match *, size_t) returning action */
    std::size_t raw_count = 0;
    TBS_CPP_CHECK(
        target.scan([&raw_count](const tbs::match *m, std::size_t n) -> tbs::action {
            for (std::size_t i = 0; i < n; ++i) {
                TBS_CPP_CHECK(m[i].user_data != nullptr);
            }
            raw_count += n;
            return tbs::action::continue_scan;
        }) == tbs::status::success
    );
    TBS_CPP_CHECK(raw_count == 6);

    /* 3. scan_each early stop */
    std::size_t stopped_at = 0;
    TBS_CPP_CHECK(
        target.scan_each([&stopped_at](const tbs::match &m) -> tbs::action {
            (void)tbs::user_data_as<int>(m);
            ++stopped_at;
            return stopped_at >= 2 ? tbs::action::stop : tbs::action::continue_scan;
        }) == tbs::status::success
    );
    TBS_CPP_CHECK(stopped_at == 2);
}

static void test_many_patterns_heap_path() {
    auto scanner = tbs::scanner::create(tbs::backend::auto_select);
    TBS_CPP_CHECK(scanner.valid());

    const std::array<std::uint8_t, 8> buf = {1, 2, 3, 4, 5, 6, 7, 8};
    const tbs::region reg = tbs::make_region(buf);
    std::vector<tbs::pattern> pats(40, tbs::pattern{"03 04", reg});

    tbs::target target;
    TBS_CPP_CHECK(tbs::target::create(scanner, pats, target) == tbs::status::success);

    std::vector<tbs::match> hits;
    TBS_CPP_CHECK(target.scan_all(hits) == tbs::status::success);
    TBS_CPP_CHECK(hits.size() == 40);
}

static void test_errors() {
    auto scanner = tbs::scanner::create(tbs::backend::auto_select);
    tbs::target target;
    const std::array<std::uint8_t, 4> buf = {1, 2, 3, 4};
    const tbs::region reg = tbs::make_region(buf);

    TBS_CPP_CHECK(
        tbs::target::create(scanner, {tbs::pattern{"invalid_sig", reg}}, target) ==
        tbs::status::invalid_pattern
    );
    TBS_CPP_CHECK(!target.valid());
    TBS_CPP_CHECK(tbs::status_string(tbs::status::invalid_pattern) != nullptr);
    TBS_CPP_CHECK(tbs::backend_string(tbs::backend::avx2) != nullptr);
    TBS_CPP_CHECK(tbs::scanner::is_supported(tbs::backend::scalar));
}

int main() {
    test_raii_and_moves();
    test_callbacks_and_containers();
    test_many_patterns_heap_path();
    test_errors();
    std::printf("test_cpp passed\n");
    return 0;
}
