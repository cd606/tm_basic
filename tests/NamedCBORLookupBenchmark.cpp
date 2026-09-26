#include <tm_kit/basic/SerializationHelperMacros.hpp>
#include <tm_kit/basic/ByteData.hpp>

#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <string>

#define TWO_FIELDS ((int32_t, f0)) ((int32_t, f1))
#define EIGHT_FIELDS \
    ((int32_t, f0)) ((int32_t, f1)) ((int32_t, f2)) ((int32_t, f3)) \
    ((int32_t, f4)) ((int32_t, f5)) ((int32_t, f6)) ((int32_t, f7))
#define SIXTEEN_FIELDS \
    EIGHT_FIELDS \
    ((int32_t, f8)) ((int32_t, f9)) ((int32_t, f10)) ((int32_t, f11)) \
    ((int32_t, f12)) ((int32_t, f13)) ((int32_t, f14)) ((int32_t, f15))

namespace dev { namespace cd606 { namespace tm { namespace basic { namespace lookup_benchmark {
    TM_BASIC_CBOR_CAPABLE_STRUCT(Two, TWO_FIELDS)
    TM_BASIC_CBOR_CAPABLE_STRUCT(Eight, EIGHT_FIELDS)
    TM_BASIC_CBOR_CAPABLE_STRUCT(Sixteen, SIXTEEN_FIELDS)
} } } } }

TM_BASIC_CBOR_CAPABLE_STRUCT_SERIALIZE(dev::cd606::tm::basic::lookup_benchmark::Two, TWO_FIELDS)
TM_BASIC_CBOR_CAPABLE_STRUCT_SERIALIZE(dev::cd606::tm::basic::lookup_benchmark::Eight, EIGHT_FIELDS)
TM_BASIC_CBOR_CAPABLE_STRUCT_SERIALIZE(dev::cd606::tm::basic::lookup_benchmark::Sixteen, SIXTEEN_FIELDS)

namespace {
    using namespace dev::cd606::tm::basic;
    using namespace dev::cd606::tm::basic::lookup_benchmark;
    volatile std::uint64_t observed = 0;

    template <class T>
    void run(char const *name, T const &source, std::size_t iterations) {
        std::string encoded = bytedata_utils::RunCBORSerializer<T>::apply(source);
        T output {};
        for (int i=0; i<1000; ++i) {
            if (!bytedata_utils::RunDeserializer<T>::applyInPlace(output, encoded)) {
                std::abort();
            }
        }
        std::uint64_t checksum = 0;
        auto begin = std::chrono::steady_clock::now();
        for (std::size_t i=0; i<iterations; ++i) {
            if (!bytedata_utils::RunDeserializer<T>::applyInPlace(output, encoded)) {
                std::abort();
            }
            checksum += static_cast<std::uint64_t>(output.f0);
        }
        auto elapsed = std::chrono::steady_clock::now()-begin;
        observed = checksum;
        std::cout << name << ' ' <<
            std::chrono::duration<double, std::nano>(elapsed).count()/iterations << " ns/decode\n";
    }
}

int main() {
    run("two", Two {1, 2}, 300000);
    run("eight", Eight {1, 2, 3, 4, 5, 6, 7, 8}, 300000);
    run("sixteen", Sixteen {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16}, 300000);
}
