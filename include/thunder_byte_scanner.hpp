#ifndef THUNDER_BYTE_SCANNER_HPP
#define THUNDER_BYTE_SCANNER_HPP

#include "thunder_byte_scanner.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace tbs {

enum class status : int {
    success = tbs_status_success,
    invalid_argument = tbs_status_invalid_argument,
    invalid_pattern = tbs_status_invalid_pattern,
    out_of_memory = tbs_status_out_of_memory,
    unsupported_backend = tbs_status_unsupported_backend,
    internal_error = tbs_status_internal_error
};

enum class backend : int {
    auto_select = tbs_backend_auto,
    scalar = tbs_backend_scalar,
    sse42 = tbs_backend_sse42,
    avx2 = tbs_backend_avx2,
    avx512 = tbs_backend_avx512
};

enum class action : int {
    continue_scan = tbs_continue,
    stop = tbs_stop
};

using region = tbs_region_t;
using match = tbs_match_t;

inline const char *status_string(status s) noexcept {
    return tbs_status_string(static_cast<tbs_status_t>(s));
}

inline const char *backend_string(backend b) noexcept {
    return tbs_backend_string(static_cast<tbs_backend_t>(b));
}

inline bool is_backend_supported(backend b) noexcept {
    return tbs_backend_is_supported(static_cast<tbs_backend_t>(b)) != 0;
}

template <typename T>
inline const T *user_data_as(const match &m) noexcept {
    return static_cast<const T *>(m.user_data);
}

constexpr region make_region(const void *data, std::size_t size) noexcept {
    return region{data, size};
}

template <typename T, std::size_t N,
          typename std::enable_if<sizeof(T) == 1, int>::type = 0>
constexpr region make_region(const T (&arr)[N]) noexcept {
    return region{arr, N};
}

inline region make_region(std::string_view sv) noexcept {
    return region{sv.data(), sv.size()};
}

template <typename Container,
          typename DataPtr = decltype(std::declval<const Container &>().data()),
          typename SizeType = decltype(std::declval<const Container &>().size()),
          typename Elem = typename std::remove_pointer<DataPtr>::type,
          typename std::enable_if<
              sizeof(Elem) == 1 &&
                  !std::is_convertible<const Container &, std::string_view>::value,
              int>::type = 0>
inline region make_region(const Container &c) noexcept {
    return region{c.data(), static_cast<std::size_t>(c.size())};
}

template <typename T, typename Alloc>
region make_region(std::vector<T, Alloc> &&) = delete;

inline region make_region(std::string &&) = delete;

class match_span {
public:
    using value_type = match;
    using const_iterator = const match *;

    constexpr match_span() noexcept = default;
    constexpr match_span(const match *data, std::size_t count) noexcept
        : data_(data), count_(count) {}

    constexpr const match *data() const noexcept { return data_; }
    constexpr std::size_t size() const noexcept { return count_; }
    constexpr bool empty() const noexcept { return count_ == 0; }
    constexpr const match &operator[](std::size_t index) const noexcept {
        return data_[index];
    }
    constexpr const_iterator begin() const noexcept { return data_; }
    constexpr const_iterator end() const noexcept { return data_ + count_; }

private:
    const match *data_ = nullptr;
    std::size_t count_ = 0;
};

/**
 * Non-owning pattern descriptor referencing a signature string and region array.
 * The referenced regions array must outlive target compilation.
 */
class pattern {
public:
    constexpr pattern() noexcept : raw_{nullptr, nullptr, 0, nullptr} {}

    constexpr pattern(
        const char *signature,
        const region *regions,
        std::size_t region_count,
        const void *user_data = nullptr
    ) noexcept
        : raw_{signature, regions, region_count, user_data} {}

    pattern(
        const char *signature,
        const region &single_region,
        const void *user_data = nullptr
    ) noexcept
        : raw_{signature, &single_region, 1, user_data} {}

    pattern(const char *, region &&, const void * = nullptr) = delete;

    template <std::size_t N>
    constexpr pattern(
        const char *signature,
        const region (&regions)[N],
        const void *user_data = nullptr
    ) noexcept
        : raw_{signature, regions, N, user_data} {}

    template <typename Container,
              typename DataPtr = decltype(std::declval<const Container &>().data()),
              typename SizeType = decltype(std::declval<const Container &>().size()),
              typename std::enable_if<
                  std::is_convertible<DataPtr, const region *>::value,
                  int>::type = 0>
    pattern(
        const char *signature,
        const Container &regions,
        const void *user_data = nullptr
    ) noexcept
        : raw_{
              signature,
              regions.data(),
              static_cast<std::size_t>(regions.size()),
              user_data
          } {}

    template <typename T, typename Alloc>
    pattern(const char *, std::vector<T, Alloc> &&, const void * = nullptr) = delete;

    constexpr const tbs_pattern_t &raw() const noexcept { return raw_; }

private:
    tbs_pattern_t raw_;
};

/**
 * Move-only RAII wrapper for tbs_scanner_t.
 * Must outlive all targets created from it.
 */
class scanner {
public:
    scanner() noexcept = default;

    explicit scanner(tbs::backend b) noexcept
        : handle_(tbs_create(static_cast<tbs_backend_t>(b))) {}

    ~scanner() noexcept {
        reset();
    }

    scanner(const scanner &) = delete;
    scanner &operator=(const scanner &) = delete;

    scanner(scanner &&other) noexcept : handle_(other.release()) {}

    scanner &operator=(scanner &&other) noexcept {
        if (this != &other) {
            reset(other.release());
        }
        return *this;
    }

    static scanner create(tbs::backend b = tbs::backend::auto_select) noexcept {
        return scanner(b);
    }

    static bool is_supported(tbs::backend b) noexcept {
        return is_backend_supported(b);
    }

    bool valid() const noexcept { return handle_ != nullptr; }
    explicit operator bool() const noexcept { return valid(); }

    tbs::backend backend() const noexcept {
        return static_cast<tbs::backend>(tbs_scanner_backend(handle_));
    }

    tbs_scanner_t *native_handle() const noexcept { return handle_; }

    void reset(tbs_scanner_t *ptr = nullptr) noexcept {
        if (handle_ != nullptr) {
            tbs_destroy(handle_);
        }
        handle_ = ptr;
    }

    tbs_scanner_t *release() noexcept {
        tbs_scanner_t *tmp = handle_;
        handle_ = nullptr;
        return tmp;
    }

private:
    tbs_scanner_t *handle_ = nullptr;
};

/**
 * Move-only RAII wrapper for tbs_target_t.
 * Region memory buffers and pattern user_data remain caller-owned.
 */
class target {
public:
    target() noexcept = default;

    ~target() noexcept {
        reset();
    }

    target(const target &) = delete;
    target &operator=(const target &) = delete;

    target(target &&other) noexcept : handle_(other.release()) {}

    target &operator=(target &&other) noexcept {
        if (this != &other) {
            reset(other.release());
        }
        return *this;
    }

    static tbs::status create(
        scanner &s,
        const pattern *patterns,
        std::size_t count,
        target &out_target
    ) {
        out_target.reset();
        if (patterns == nullptr || count == 0) {
            return static_cast<tbs::status>(
                tbs_target_create(s.native_handle(), nullptr, count, nullptr)
            );
        }

        constexpr std::size_t kStackCap = 32;
        std::array<tbs_pattern_t, kStackCap> stack_buf{};
        std::vector<tbs_pattern_t> heap_buf;
        tbs_pattern_t *raw_ptr = nullptr;

        if (count <= kStackCap) {
            for (std::size_t i = 0; i < count; ++i) {
                stack_buf[i] = patterns[i].raw();
            }
            raw_ptr = stack_buf.data();
        } else {
            heap_buf.resize(count);
            for (std::size_t i = 0; i < count; ++i) {
                heap_buf[i] = patterns[i].raw();
            }
            raw_ptr = heap_buf.data();
        }

        tbs_target_t *raw_target = nullptr;
        tbs_status_t st = tbs_target_create(
            s.native_handle(),
            raw_ptr,
            count,
            &raw_target
        );
        if (st == tbs_status_success) {
            out_target.reset(raw_target);
        }
        return static_cast<tbs::status>(st);
    }

    static tbs::status create(
        scanner &s,
        std::initializer_list<pattern> patterns,
        target &out_target
    ) {
        return create(s, patterns.begin(), patterns.size(), out_target);
    }

    template <std::size_t N>
    static tbs::status create(
        scanner &s,
        const pattern (&patterns)[N],
        target &out_target
    ) {
        return create(s, patterns, N, out_target);
    }

    template <typename Container,
              typename DataPtr = decltype(std::declval<const Container &>().data()),
              typename SizeType = decltype(std::declval<const Container &>().size()),
              typename std::enable_if<
                  std::is_convertible<DataPtr, const pattern *>::value,
                  int>::type = 0>
    static tbs::status create(
        scanner &s,
        const Container &patterns,
        target &out_target
    ) {
        return create(
            s,
            patterns.data(),
            static_cast<std::size_t>(patterns.size()),
            out_target
        );
    }

    /**
     * Scans with a batch callback accepting either:
     *   - tbs::match_span -> tbs::action or void
     *   - (const tbs::match *, std::size_t) -> tbs::action or void
     */
    template <typename Callback>
    tbs::status scan(Callback &&cb) const {
        using Fn = typename std::remove_reference<Callback>::type;
        Fn &fn = cb;

        struct adapter_t {
            static tbs_action_t call(
                const tbs_match_t *matches,
                std::size_t count,
                void *ud
            ) {
                Fn *callable = static_cast<Fn *>(ud);
                if constexpr (std::is_invocable_v<Fn &, match_span>) {
                    using Ret = std::invoke_result_t<Fn &, match_span>;
                    if constexpr (std::is_same_v<Ret, tbs::action>) {
                        return static_cast<tbs_action_t>(
                            (*callable)(match_span(matches, count))
                        );
                    } else {
                        (*callable)(match_span(matches, count));
                        return tbs_continue;
                    }
                } else {
                    static_assert(
                        std::is_invocable_v<Fn &, const match *, std::size_t>,
                        "Callback must accept (tbs::match_span) or "
                        "(const tbs::match *, std::size_t)"
                    );
                    using Ret = std::invoke_result_t<Fn &, const match *, std::size_t>;
                    if constexpr (std::is_same_v<Ret, tbs::action>) {
                        return static_cast<tbs_action_t>((*callable)(matches, count));
                    } else {
                        (*callable)(matches, count);
                        return tbs_continue;
                    }
                }
            }
        };

        return static_cast<tbs::status>(
            tbs_target_scan(handle_, &adapter_t::call, &fn)
        );
    }

    /**
     * Scans and invokes cb(const tbs::match &) for each verified match.
     * Callback may return tbs::action or void.
     */
    template <typename Callback>
    tbs::status scan_each(Callback &&cb) const {
        using Fn = typename std::remove_reference<Callback>::type;
        static_assert(
            std::is_invocable_v<Fn &, const match &>,
            "Callback must accept (const tbs::match &)"
        );
        Fn &fn = cb;

        return scan([&fn](match_span batch) -> tbs::action {
            for (const match &m : batch) {
                if constexpr (std::is_same_v<
                                  std::invoke_result_t<Fn &, const match &>,
                                  tbs::action>) {
                    if (fn(m) == tbs::action::stop) {
                        return tbs::action::stop;
                    }
                } else {
                    fn(m);
                }
            }
            return tbs::action::continue_scan;
        });
    }

    tbs::status scan_all(std::vector<match> &out_matches) const {
        out_matches.clear();
        return scan([&out_matches](match_span batch) {
            out_matches.insert(out_matches.end(), batch.begin(), batch.end());
        });
    }

    bool valid() const noexcept { return handle_ != nullptr; }
    explicit operator bool() const noexcept { return valid(); }

    tbs_target_t *native_handle() const noexcept { return handle_; }

    void reset(tbs_target_t *ptr = nullptr) noexcept {
        if (handle_ != nullptr) {
            tbs_target_destroy(handle_);
        }
        handle_ = ptr;
    }

    tbs_target_t *release() noexcept {
        tbs_target_t *tmp = handle_;
        handle_ = nullptr;
        return tmp;
    }

private:
    tbs_target_t *handle_ = nullptr;
};

} // namespace tbs

#endif // THUNDER_BYTE_SCANNER_HPP
