#include <tm_kit/basic/SerializationHelperMacros.hpp>
#include <tm_kit/basic/ByteData.hpp>

#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

#define SMALL_FIELDS ((int32_t, f0)) ((int32_t, f1))
#define LARGE_FIELDS \
    ((int32_t, f0)) ((int32_t, f1)) ((int32_t, f2)) ((int32_t, f3)) \
    ((int32_t, f4)) ((int32_t, f5)) ((int32_t, f6)) ((int32_t, f7)) \
    ((int32_t, f8)) ((int32_t, f9)) ((int32_t, f10)) ((int32_t, f11)) \
    ((int32_t, f12)) ((int32_t, f13)) ((int32_t, f14)) ((int32_t, f15))
#define PARENT_FIELDS \
    ((dev::cd606::tm::basic::lookup_test::Small, child)) ((int32_t, id))
#define BOX_FIELDS ((T, value)) ((int32_t, id))

namespace dev { namespace cd606 { namespace tm { namespace basic { namespace lookup_test {
    TM_BASIC_CBOR_CAPABLE_STRUCT(Small, SMALL_FIELDS)
    TM_BASIC_CBOR_CAPABLE_STRUCT(Large, LARGE_FIELDS)
    TM_BASIC_CBOR_CAPABLE_STRUCT(Parent, PARENT_FIELDS)
    TM_BASIC_CBOR_CAPABLE_TEMPLATE_STRUCT(((typename, T)), Box, BOX_FIELDS)
} } } } }

TM_BASIC_CBOR_CAPABLE_STRUCT_SERIALIZE(dev::cd606::tm::basic::lookup_test::Small, SMALL_FIELDS)
TM_BASIC_CBOR_CAPABLE_STRUCT_SERIALIZE(dev::cd606::tm::basic::lookup_test::Large, LARGE_FIELDS)
TM_BASIC_CBOR_CAPABLE_STRUCT_SERIALIZE(dev::cd606::tm::basic::lookup_test::Parent, PARENT_FIELDS)
TM_BASIC_CBOR_CAPABLE_TEMPLATE_STRUCT_SERIALIZE(((typename, T)), dev::cd606::tm::basic::lookup_test::Box, BOX_FIELDS)

#include <tm_kit/basic/NlohmannJsonInterop.hpp>

namespace {
    using namespace dev::cd606::tm::basic;
    using namespace dev::cd606::tm::basic::lookup_test;

    void check(bool condition, char const *message) {
        if (!condition) {
            std::cerr << message << '\n';
            std::exit(1);
        }
    }

    std::string namedMap(std::vector<std::pair<std::string, int32_t>> const &fields) {
        std::string encoded(bytedata_utils::RunCBORSerializer<std::size_t>::calculateSize(fields.size()), '\0');
        bytedata_utils::RunCBORSerializer<std::size_t>::apply(fields.size(), encoded.data());
        encoded[0] = static_cast<char>(static_cast<unsigned char>(encoded[0]) | 0xa0);
        for (auto const &field : fields) {
            encoded += bytedata_utils::RunCBORSerializer<std::string>::apply(field.first);
            encoded += bytedata_utils::RunCBORSerializer<int32_t>::apply(field.second);
        }
        return encoded;
    }

    void testSmallLookup() {
        Small output {};
        auto reversed = namedMap({{"f1", 22}, {"f0", 11}});
        check(bytedata_utils::RunDeserializer<Small>::applyInPlace(output, reversed), "small reordered decode");
        check(output.f0 == 11 && output.f1 == 22, "small reordered values");
        check(bytedata_utils::RunDeserializer<Small>::applyInPlace(output, reversed), "duplicate state reset between decodes");
        auto value = bytedata_utils::RunDeserializer<Small>::apply(reversed);
        check(value && value->f0 == 11 && value->f1 == 22, "value-returning decode");

        check(!bytedata_utils::RunDeserializer<Small>::applyInPlace(output, namedMap({{"f0", 1}, {"f0", 2}})), "duplicate name rejected");
        check(!bytedata_utils::RunDeserializer<Small>::applyInPlace(output, namedMap({{"f0", 1}, {"other", 2}})), "unknown name rejected");
        check(!bytedata_utils::RunDeserializer<Small>::applyInPlace(output, namedMap({{"f0", 1}, {"f1", 2}, {"other", 3}})), "extra field rejected");
        check(bytedata_utils::RunDeserializer<Small>::applyInPlace(output, reversed), "decode after rejected input");
    }

    void testLargeLookup() {
        std::vector<std::pair<std::string, int32_t>> fields;
        for (int32_t i=15; i>=0; --i) {
            fields.emplace_back("f"+std::to_string(i), i+100);
        }
        Large output {};
        auto reversed = namedMap(fields);
        check(bytedata_utils::RunDeserializer<Large>::applyInPlace(output, reversed), "large reordered decode");
        check(output.f0 == 100 && output.f7 == 107 && output.f15 == 115, "large reordered values");
        check(bytedata_utils::RunDeserializer<Large>::applyInPlace(output, reversed), "large duplicate state reset");
        fields.back().first = "f1";
        check(!bytedata_utils::RunDeserializer<Large>::applyInPlace(output, namedMap(fields)), "large duplicate name rejected");
    }

    void testTemplateLookup() {
        Box<int32_t> output {};
        auto encoded = namedMap({{"id", 7}, {"value", 42}});
        check(bytedata_utils::RunDeserializer<Box<int32_t>>::applyInPlace(output, encoded), "template struct decode");
        check(output.value == 42 && output.id == 7, "template struct values");
    }

    void testSimdJsonDom() {
        simdjson::dom::parser parser;
        simdjson::padded_string input {std::string_view {R"({"child":{"f1":22,"f0":11},"id":7})"}};
        auto parsed = parser.parse(input);
        check(!parsed.error(), "JSON parse");
        Parent output {};
        check(nlohmann_json_interop::JsonDecoder<Parent>::read_simd(parsed.value(), std::nullopt, output), "nested DOM decode");
        check(output.child.f0 == 11 && output.child.f1 == 22 && output.id == 7, "nested DOM values");

        simdjson::padded_string nullInput {std::string_view {R"({"f0":null,"f1":9})"}};
        auto nullParsed = parser.parse(nullInput);
        check(!nullParsed.error(), "null JSON parse");
        Small optionalOutput {};
        check(nlohmann_json_interop::JsonDecoder<Small>::read_simd(nullParsed.value(), std::nullopt, optionalOutput), "null DOM decode");
        check(optionalOutput.f0 == 0 && optionalOutput.f1 == 9, "null DOM values");
    }
}

int main() {
    testSmallLookup();
    testLargeLookup();
    testTemplateLookup();
    testSimdJsonDom();
}
