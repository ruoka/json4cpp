// Copyright (c) 2025-2026 Kaius Ruokonen. All rights reserved.
// SPDX-License-Identifier: MIT
// See the LICENSE file in the project root for full license text.

import std;
import xson;
import tester;

using namespace std::string_literals;
using namespace xson::fast;

namespace xson::fast_test {

auto register_tests()
{
    using tester::basic::test_case;
    using namespace tester::assertions;

    test_case("Byte, [xson]") = [] {
        auto ss = std::stringstream{};

        auto b1 = std::uint8_t{1};
        xson::fast::encode(ss, b1);

        auto b2 = std::uint8_t{0};
        xson::fast::decode(ss, b2);

        require_eq(b1, b2);
    };

    test_case("UInteger32, [xson]") = [] {
        auto ss = std::stringstream{};

        auto i1 = std::uint32_t{1234567};
        xson::fast::encode(ss, i1);

        auto i2 = std::uint32_t{0};
        xson::fast::decode(ss, i2);

        require_eq(i1, i2);
    };

    test_case("Integer32, [xson]") = [] {
        auto ss = std::stringstream{};

        auto i1 = std::int32_t{-1234567};
        xson::fast::encode(ss, i1);

        auto i2 = std::int32_t{0};
        xson::fast::decode(ss, i2);

        require_eq(i1, i2);
    };

    test_case("UInteger64, [xson]") = [] {
        auto ss = std::stringstream{};

        auto i1 = std::uint64_t{1234567};
        xson::fast::encode(ss, i1);

        auto i2 = std::uint64_t{0};
        xson::fast::decode(ss, i2);

        require_eq(i1, i2);
    };

    test_case("Integer64, [xson]") = [] {
        auto ss = std::stringstream{};

        auto i1 = std::int64_t{-1234567898765432};
        xson::fast::encode(ss, i1);

        auto i2 = std::int64_t{1};
        xson::fast::decode(ss, i2);
        require_eq(i1, i2);
    };

    test_case("Integer64 full range round-trip, [xson]") = [] {
        auto round_trip = [](std::int64_t in) {
            auto ss = std::stringstream{};
            xson::fast::encode(ss, in);
            auto out = std::int64_t{0};
            xson::fast::decode(ss, out);
            return out;
        };

        require_eq(round_trip(std::numeric_limits<std::int64_t>::min()),
                   std::numeric_limits<std::int64_t>::min());
        require_eq(round_trip(std::numeric_limits<std::int64_t>::max()),
                   std::numeric_limits<std::int64_t>::max());
        require_eq(round_trip(0x4000000000000000ll), 0x4000000000000000ll); // 2^62
        require_eq(round_trip(-0x4000000000000000ll - 1), -0x4000000000000000ll - 1);
    };

    test_case("UInteger64 full range round-trip, [xson]") = [] {
        auto round_trip = [](std::uint64_t in) {
            auto ss = std::stringstream{};
            xson::fast::encode(ss, in);
            auto out = std::uint64_t{0};
            xson::fast::decode(ss, out);
            return out;
        };

        require_eq(round_trip(0ull), 0ull);
        require_eq(round_trip(0x7fffffffffffffffull), 0x7fffffffffffffffull); // 2^63-1
        require_eq(round_trip(0x8000000000000000ull), 0x8000000000000000ull); // 2^63
        require_eq(round_trip(std::numeric_limits<std::uint64_t>::max()),
                   std::numeric_limits<std::uint64_t>::max());
    };

    test_case("Overlong varint rejected, [xson]") = [] {
        // Regression: decode shifted every continuation byte into a fixed-width
        // register with no length cap. An 11-byte uint64/int64 (or 6-byte
        // uint32/int32) that still ends with the stop bit used to "succeed" with
        // high payload bits shifted away — e.g. [0x01, nine 0x00, 0x80] → 0
        // instead of failing. FSON integers/doubles/timestamps all use these
        // decoders, so overlong wire forms silently corrupted stored values.
        auto overlong64 = [] {
            auto ss = std::stringstream{};
            ss.put(char{0x01});
            for(int i = 0; i < 9; ++i)
                ss.put(char{0x00});
            ss.put(static_cast<char>(0x80)); // 11th byte, stop bit set
            return ss;
        };

        require_throws([&]{
            auto ss = overlong64();
            auto out = std::uint64_t{0xdeadbeef};
            xson::fast::decode(ss, out);
        });
        require_throws([&]{
            auto ss = overlong64();
            auto out = std::int64_t{0xdeadbeef};
            xson::fast::decode(ss, out);
        });

        auto overlong32 = [] {
            auto ss = std::stringstream{};
            ss.put(char{0x01});
            for(int i = 0; i < 4; ++i)
                ss.put(char{0x00});
            ss.put(static_cast<char>(0x80)); // 6th byte, stop bit set
            return ss;
        };

        require_throws([&]{
            auto ss = overlong32();
            auto out = std::uint32_t{0xdeadbeef};
            xson::fast::decode(ss, out);
        });
        require_throws([&]{
            auto ss = overlong32();
            auto out = std::int32_t{0x12345678};
            xson::fast::decode(ss, out);
        });
    };

    test_case("Varint overflow within max bytes rejected, [xson]") = [] {
        // ceil(bits/7) still admits more payload bits than the destination
        // holds (5×7=35>32, 10×7=70>64). Without a pre-shift overflow check,
        // those forms terminate legally but drop high bits — e.g. uint64
        // [0x02, eight 0x00, 0x80] → 0, int64 [0x01, eight 0x00, 0x80] → INT64_MIN.
        {
            auto ss = std::stringstream{};
            ss.put(char{0x02});
            for(int i = 0; i < 8; ++i)
                ss.put(char{0x00});
            ss.put(static_cast<char>(0x80));
            require_throws([&]{
                auto out = std::uint64_t{0};
                xson::fast::decode(ss, out);
            });
        }
        {
            auto ss = std::stringstream{};
            ss.put(char{0x01});
            for(int i = 0; i < 8; ++i)
                ss.put(char{0x00});
            ss.put(static_cast<char>(0x80));
            require_throws([&]{
                auto out = std::int64_t{0};
                xson::fast::decode(ss, out);
            });
        }
        {
            auto ss = std::stringstream{};
            ss.put(char{0x10});
            for(int i = 0; i < 3; ++i)
                ss.put(char{0x00});
            ss.put(static_cast<char>(0x80));
            require_throws([&]{
                auto out = std::uint32_t{0};
                xson::fast::decode(ss, out);
            });
        }
        {
            // 0x08 << 28 = 2^31 — does not fit signed 32-bit; used to wrap to INT32_MIN.
            auto ss = std::stringstream{};
            ss.put(char{0x08});
            for(int i = 0; i < 3; ++i)
                ss.put(char{0x00});
            ss.put(static_cast<char>(0x80));
            require_throws([&]{
                auto out = std::int32_t{0};
                xson::fast::decode(ss, out);
            });
        }
    };

    test_case("Signed varint size is canonical for small negatives, [xson]") = [] {
        // Regression: thresholds were written as 0x00000000ffffffc0ll etc., which
        // are large positives, so every negative failed the 1–4 byte checks and
        // encoded as at least 5 bytes (e.g. -1 → 7f 7f 7f 7f ff instead of ff).
        auto encoded_size = [](std::int64_t v) {
            auto ss = std::stringstream{};
            xson::fast::encode(ss, v);
            return ss.str().size();
        };

        require_eq(encoded_size(-1), 1uz);
        require_eq(encoded_size(-64), 1uz);
        require_eq(encoded_size(-65), 2uz);
        require_eq(encoded_size(-8192), 2uz);
        require_eq(encoded_size(-8193), 3uz);
        require_eq(encoded_size(-1048576), 3uz);
        require_eq(encoded_size(-1048577), 4uz);
        require_eq(encoded_size(-134217728), 4uz);
        require_eq(encoded_size(-134217729), 5uz);

        auto ss = std::stringstream{};
        xson::fast::encode(ss, std::int64_t{-1});
        require_eq(static_cast<unsigned char>(ss.str()[0]), 0xffu);
    };

    test_case("Fast String, [xson]") = [] {
        auto ss = std::stringstream{};

        const auto s1 = "1234567 Kaius Ruokonen \n\t x"s;
        xson::fast::encode(ss, s1);

        auto s2 = ""s;
        xson::fast::decode(ss, s2);

        require_eq(s1, s2);
    };

    test_case("String UTF-8 round-trip, [xson]") = [] {
        // Single-pass encode: ASCII bypasses the escape branch; high bytes are
        // streamed as ESC+hex with no temporary and no pre-scan.
        auto round_trip = [](const std::string& in) {
            auto ss = std::stringstream{};
            xson::fast::encode(ss, in);
            auto out = ""s;
            xson::fast::decode(ss, out);
            return out;
        };

        require_eq(round_trip("plain"s), "plain"s);
        require_eq(round_trip("café 世界 🌍"s), "café 世界 🌍"s);
        // Split the literal so \x01 is not greedily parsed as \x01b.
        require_eq(round_trip("a\x01" "b"s), "a\x01" "b"s);
    };

    test_case("String empty and NUL round-trip, [xson]") = [] {
        // Lone 0x80 is empty; NUL is escaped so it cannot collide with that marker.
        auto round_trip = [](const std::string& in) {
            auto ss = std::stringstream{};
            xson::fast::encode(ss, in);
            auto out = "sentinel"s;
            xson::fast::decode(ss, out);
            return out;
        };

        const auto nul = std::string(1, '\0');
        const auto with_nul = "a"s + nul + "b"s;

        require_eq(round_trip(""s), ""s);
        require_true(round_trip(""s).empty());
        require_eq(round_trip(nul), nul);
        require_eq(round_trip(nul).size(), 1uz);
        require_eq(round_trip(with_nul), with_nul);
    };

    test_case("String malformed escape throws, [xson]") = [] {
        require_throws([] {
            auto s = "\x01"s;
            unescape_inplace(s);
        });
        require_throws([] {
            auto s = "\x01G0"s;
            unescape_inplace(s);
        });
    };

    test_case("Timestamp pre-epoch round-trip, [xson]") = [] {
        // Regression: milliseconds were cast through uint64_t, so negative
        // (pre-Unix-epoch) counts wrapped and decoded as far-future times.
        using namespace std::chrono;
        auto round_trip = [](system_clock::time_point in) {
            auto ss = std::stringstream{};
            xson::fast::encode(ss, in);
            auto out = system_clock::time_point{};
            xson::fast::decode(ss, out);
            return out;
        };

        const auto before_epoch = system_clock::time_point{milliseconds{-1}};
        const auto apollo = sys_days{year{1969}/month{7}/day{20}};
        const auto epoch = system_clock::time_point{};
        const auto after_epoch = system_clock::time_point{milliseconds{1}};

        require_eq(round_trip(before_epoch), before_epoch);
        require_eq(round_trip(apollo), apollo);
        require_eq(round_trip(epoch), epoch);
        require_eq(round_trip(after_epoch), after_epoch);
    };

    test_case("Timestamp rejects out-of-range milliseconds, [xson]") = [] {
        // The accepted range is the clock duration's numeric_limits, not
        // numeric_limits<int64_t>: a finer duration cannot hold every int64
        // millisecond count.
        using namespace std::chrono;
        auto decode_ms = [](std::int64_t ms) {
            auto ss = std::stringstream{};
            xson::fast::encode(ss, ms);
            auto tp = system_clock::time_point{};
            xson::fast::decode(ss, tp);
            return tp;
        };

        require_throws([&]{ (void)decode_ms(std::numeric_limits<std::int64_t>::max()); });
        require_throws([&]{ (void)decode_ms(std::numeric_limits<std::int64_t>::min()); });

        using rep = system_clock::duration::rep;
        constexpr auto max_ms = duration_cast<milliseconds>(system_clock::duration{std::numeric_limits<rep>::max()});
        constexpr auto min_ms = duration_cast<milliseconds>(system_clock::duration{std::numeric_limits<rep>::min()});
        require_eq(decode_ms(max_ms.count()), system_clock::time_point{max_ms});
        require_eq(decode_ms(min_ms.count()), system_clock::time_point{min_ms});
    };

    return 0;
}

const auto _ = register_tests();

} // namespace xson::fast_test

