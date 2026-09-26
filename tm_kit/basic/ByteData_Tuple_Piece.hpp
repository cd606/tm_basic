namespace bytedata_tuple_helper {
    inline std::optional<std::tuple<std::string_view, size_t>> parseCBORFieldName(std::string_view const &data, size_t start) {
        if (start >= data.size() || (static_cast<uint8_t>(data[start]) & 0xe0) != 0x60) {
            return std::nullopt;
        }
        auto length = parseCBORUnsignedInt<size_t>(data, start);
        if (!length) {
            return std::nullopt;
        }
        auto headerSize = std::get<1>(*length);
        auto nameSize = std::get<0>(*length);
        if (headerSize > data.size()-start || nameSize > data.size()-start-headerSize) {
            return std::nullopt;
        }
        return std::tuple<std::string_view, size_t> {
            data.substr(start+headerSize, nameSize), headerSize+nameSize
        };
    }
    template <class TupleType, int Idx, class FirstRemainingA, class... OtherRemainingAs>
    std::size_t runTupleUnsafeCBORSerializerPiece(TupleType const &data, char *output) {
        auto s = RunCBORSerializer<FirstRemainingA>::apply(std::get<Idx>(data), output);
        if constexpr (sizeof...(OtherRemainingAs) > 0) {
            s += runTupleUnsafeCBORSerializerPiece<TupleType, Idx+1, OtherRemainingAs...>(data, output+s);
        }
        return s;
    }
    template <class TupleType, int Idx, class FirstRemainingA, class... OtherRemainingAs>
    std::size_t runTupleUnsafeCBORSerializerWithNameListPiece(TupleType const &data, std::array<std::string, Idx+sizeof...(OtherRemainingAs)+1> const &nameList, char *output) {
        auto s = RunCBORSerializer<std::string>::apply(nameList[Idx], output);
        auto v = RunCBORSerializer<FirstRemainingA>::apply(std::get<Idx>(data), output+s);
        s += v;
        if constexpr (sizeof...(OtherRemainingAs) > 0) {
            s += runTupleUnsafeCBORSerializerWithNameListPiece<TupleType, Idx+1, OtherRemainingAs...>(data, nameList, output+s);
        }
        return s;
    }
    template <class TupleType, int Idx, class FirstRemainingA, class... OtherRemainingAs>
    std::size_t runTupleCBORSizeCalculationPiece(TupleType const &data) {
        auto s = RunCBORSerializer<FirstRemainingA>::calculateSize(std::get<Idx>(data));
        if constexpr (sizeof...(OtherRemainingAs) > 0) {
            s += runTupleCBORSizeCalculationPiece<TupleType, Idx+1, OtherRemainingAs...>(data);
        }
        return s;
    }
    template <class TupleType, int Idx, class FirstRemainingA, class... OtherRemainingAs>
    std::size_t runTupleCBORSizeCalculationWithNameListPiece(TupleType const &data, std::array<std::string, Idx+sizeof...(OtherRemainingAs)+1> const &nameList) {
        auto s = RunCBORSerializer<std::string>::calculateSize(nameList[Idx]);
        auto v = RunCBORSerializer<FirstRemainingA>::calculateSize(std::get<Idx>(data));
        s += v;
        if constexpr (sizeof...(OtherRemainingAs) > 0) {
            s += runTupleCBORSizeCalculationWithNameListPiece<TupleType, Idx+1, OtherRemainingAs...>(data, nameList);
        }
        return s;
    }
    template <class TupleType, int Idx, class CurrentA>
    int32_t oneCBORFieldParsingFunc(TupleType &output, std::string_view const &data, size_t start, size_t &accumLen) {
        auto a = RunCBORDeserializer<CurrentA>::apply(data, start);
        if (!a) {
            return -1;
        }
        std::get<Idx>(output) = std::move(std::get<0>(*a));
        accumLen += std::get<1>(*a);
        return static_cast<int32_t>(std::get<1>(*a));
    }
    template <class TupleType, int Idx, class FirstRemainingA, class... OtherRemainingAs>
    bool runTupleCBORDeserializerPiece(std::size_t inputSize, TupleType &output, std::string_view const &data, size_t start, size_t &accumLen) {
        if (Idx >= inputSize) {
            return true;
        }
        int32_t oneParsingRet = oneCBORFieldParsingFunc<TupleType, Idx, FirstRemainingA>(output, data, start, accumLen);
        if (oneParsingRet < 0) {
            return false;
        }
        if constexpr (sizeof...(OtherRemainingAs) > 0) {
            return runTupleCBORDeserializerPiece<TupleType, Idx+1, OtherRemainingAs...>(inputSize, output, data, start+static_cast<size_t>(oneParsingRet), accumLen);
        } else {
            return true;
        }
    }
    template <class TupleType, int Idx, class CurrentA>
    int32_t oneCBORFieldInPlaceParsingFunc(TupleType &output, std::string_view const &data, size_t start, size_t &accumLen) {
        auto a = RunCBORDeserializer<CurrentA>::applyInPlace(std::get<Idx>(output), data, start);
        if (!a) {
            return -1;
        }
        accumLen += *a;
        return static_cast<int32_t>(*a);
    }
    template <class TupleType, int Idx, class FirstRemainingA, class... OtherRemainingAs>
    bool runTupleCBORDeserializerInPlacePiece(std::size_t inputSize, TupleType &output, std::string_view const &data, size_t start, size_t &accumLen) {
        if (Idx >= inputSize) {
            return true;
        }
        int32_t oneParsingRet = oneCBORFieldInPlaceParsingFunc<TupleType, Idx, FirstRemainingA>(output, data, start, accumLen);
        if (oneParsingRet < 0) {
            return false;
        }
        if constexpr (sizeof...(OtherRemainingAs) > 0) {
            return runTupleCBORDeserializerInPlacePiece<TupleType, Idx+1, OtherRemainingAs...>(inputSize, output, data, start+static_cast<size_t>(oneParsingRet), accumLen);
        } else {
            return true;
        }
    }

    template <class TupleType, bool InPlace>
    struct CBORFieldLookup;

    template <class... As, bool InPlace>
    struct CBORFieldLookup<std::tuple<As...>, InPlace> {
        using TupleType = std::tuple<As...>;
        static constexpr std::size_t FieldCount = sizeof...(As);
        using Parser = int32_t (*)(TupleType &, std::string_view const &, size_t, size_t &);
        std::array<std::string_view, FieldCount> names;
        std::array<Parser, FieldCount> parsers;
        std::unordered_map<std::string_view, std::size_t> indices;

        template <std::size_t... Is>
        static std::array<Parser, FieldCount> makeParsers(std::index_sequence<Is...>) {
            if constexpr (InPlace) {
                return {&oneCBORFieldInPlaceParsingFunc<TupleType, Is, As>...};
            } else {
                return {&oneCBORFieldParsingFunc<TupleType, Is, As>...};
            }
        }

        // The characters referenced by fieldNames must outlive this lookup.
        explicit CBORFieldLookup(std::array<std::string_view, FieldCount> fieldNames)
            : names(fieldNames), parsers(makeParsers(std::index_sequence_for<As...> {})) {
            if constexpr (FieldCount >= 16) {
                indices.reserve(FieldCount);
                for (std::size_t i=0; i<FieldCount; ++i) {
                    indices.emplace(names[i], i);
                }
            }
        }

        std::optional<std::size_t> find(std::string_view name) const {
            if constexpr (FieldCount < 16) {
                for (std::size_t i=0; i<FieldCount; ++i) {
                    if (names[i] == name) {
                        return i;
                    }
                }
            } else {
                auto iter = indices.find(name);
                if (iter != indices.end()) {
                    return iter->second;
                }
            }
            return std::nullopt;
        }
    };
}

template <>
struct RunCBORSerializer<std::tuple<>> {
    static std::string apply(std::tuple<> const &data) {
        std::string s;
        s.resize(calculateSize(data));
        apply(data, const_cast<char *>(s.data()));
        return s;
    }
    static std::size_t apply(std::tuple<> const &/*data*/, char *output) {
        *output = static_cast<char>(0x80);
        return 1;
    }
    static std::size_t calculateSize(std::tuple<> const &/*data*/) {
        return 1;
    }
};
template <>
struct RunCBORSerializerWithNameList<std::tuple<>, 0> {
    static std::string apply(std::tuple<> const &data, std::array<std::string, 0> const &nameList) {
        std::string s;
        s.resize(calculateSize(data, nameList)); 
        apply(data, nameList, const_cast<char *>(s.data()));
        return s;
    }
    static std::size_t apply(std::tuple<> const &/*data*/, std::array<std::string, 0> const &/*nameList*/, char *output) {
        *output = static_cast<char>(0xA0);
        return 1;
    }
    static std::size_t calculateSize(std::tuple<> const &/*data*/, std::array<std::string, 0> const &/*nameList*/) {
        return 1;
    }
};
template <>
struct RunCBORSerializerWithNameList<std::shared_ptr<const std::tuple<>>, 0> {
    static std::string apply(std::shared_ptr<const std::tuple<>> const &data, std::array<std::string, 0> const &nameList) {
        std::string s;
        s.resize(calculateSize(data, nameList)); 
        apply(data, nameList, const_cast<char *>(s.data()));
        return s;
    }
    static std::size_t apply(std::shared_ptr<const std::tuple<>> const &/*data*/, std::array<std::string, 0> const &/*nameList*/, char *output) {
        *output = static_cast<char>(0xA0);
        return 1;
    }
    static std::size_t calculateSize(std::shared_ptr<const std::tuple<>> const &/*data*/, std::array<std::string, 0> const &/*nameList*/) {
        return 1;
    }
};
template <>
struct RunCBORDeserializer<std::tuple<>> {
    static std::optional<std::tuple<std::tuple<>,size_t>> apply(std::string_view const &data, size_t start) {
        if (data.length() < start+1) {
            return std::nullopt;
        }
        if (static_cast<uint8_t>(data[start]) != 0x80) {
            return std::nullopt;
        }
        return std::optional<std::tuple<std::tuple<>,size_t>> {
            std::tuple<std::tuple<>,size_t> {
                std::tuple<> {}
                , 1
            }
        };
    }
    static std::optional<size_t> applyInPlace(std::tuple<> &/*output*/, std::string_view const &data, size_t start) {
        if (data.length() < start+1) {
            return std::nullopt;
        }
        if (static_cast<uint8_t>(data[start]) != 0x80) {
            return std::nullopt;
        }
        return 1;
    }
};
template <>
struct RunCBORDeserializerWithNameList<std::tuple<>, 0> {
    static std::optional<std::tuple<std::tuple<>,size_t>> apply(std::string_view const &data, size_t start, std::array<std::string, 0> const &/*nameList*/) {
        if (data.length() < start+1) {
            return std::nullopt;
        }
        if (static_cast<uint8_t>(data[start]) != 0xA0) {
            return std::nullopt;
        }
        return std::optional<std::tuple<std::tuple<>,size_t>> {
            std::tuple<std::tuple<>,size_t> {
                std::tuple<> {}
                , 1
            }
        };
    }
    static std::optional<size_t> applyInPlace(std::tuple<> &/*output*/, std::string_view const &data, size_t start, std::array<std::string, 0> const &/*nameList*/) {
        if (data.length() < start+1) {
            return std::nullopt;
        }
        if (static_cast<uint8_t>(data[start]) != 0xA0) {
            return std::nullopt;
        }
        return 1;
    }
};
template <>
struct RunCBORDeserializerWithNameList<std::shared_ptr<const std::tuple<>>, 0> {
    static std::optional<std::tuple<std::shared_ptr<const std::tuple<>>,size_t>> apply(std::string_view const &data, size_t start, std::array<std::string, 0> const &/*nameList*/) {
        if (data.length() < start+1) {
            return std::nullopt;
        }
        if (static_cast<uint8_t>(data[start]) != 0xA0) {
            return std::nullopt;
        }
        return std::tuple<std::shared_ptr<const std::tuple<>>,size_t> {
            std::const_pointer_cast<const std::tuple<>>(
                std::make_shared<std::tuple<>>()
            )
            , 1
        };
    }
    static std::optional<size_t> applyInPlace(std::shared_ptr<const std::tuple<>> &output, std::string_view const &data, size_t start, std::array<std::string, 0> const &/*nameList*/) {
        output.reset();
        if (data.length() < start+1) {
            return std::nullopt;
        }
        if (static_cast<uint8_t>(data[start]) != 0xA0) {
            return std::nullopt;
        }
        output = std::const_pointer_cast<const std::tuple<>>(
            std::make_shared<std::tuple<>>()
        );
        return 1;
    }
};

template <class... As>
struct RunCBORSerializer<std::tuple<As...>> {
    static std::string apply(std::tuple<As...> const &data) {
        std::string s;
        s.resize(calculateSize(data));
        apply(data, const_cast<char *>(s.data()));
        return s;
    }
    static std::size_t apply(std::tuple<As...> const &data, char *output) {
        auto s = RunCBORSerializer<size_t>::apply(sizeof...(As), output);
        output[0] = static_cast<char>(static_cast<uint8_t>(output[0]) | 0x80);
        s += bytedata_tuple_helper::runTupleUnsafeCBORSerializerPiece<
            std::tuple<As...>
            , 0
            , As...
        >(data, output+s);
        return s;
    }
    static std::size_t calculateSize(std::tuple<As...> const &data) {
        auto s = RunCBORSerializer<size_t>::calculateSize(sizeof...(As));
        s += bytedata_tuple_helper::runTupleCBORSizeCalculationPiece<
            std::tuple<As...>
            , 0
            , As...
        >(data);
        return s;
    }
};
template <class... As, size_t N>
struct RunCBORSerializerWithNameList<std::tuple<As...>, N> {
    static std::string apply(std::tuple<As...> const &data, std::array<std::string, N> const &nameList) {
        std::string s;
        s.resize(calculateSize(data, nameList));
        apply(data, nameList, const_cast<char *>(s.data()));
        return s;
    }
    static std::size_t apply(std::tuple<As...> const &data, std::array<std::string, N> const &nameList, char *output) {
        static_assert(N == sizeof...(As), "name list size must match tuple size");
        auto s = RunCBORSerializer<size_t>::apply(sizeof...(As), output);
        output[0] = static_cast<char>(static_cast<uint8_t>(output[0]) | 0xA0);
        s += bytedata_tuple_helper::runTupleUnsafeCBORSerializerWithNameListPiece<
            std::tuple<As...>
            , 0
            , As...
        >(data, nameList, output+s);
        return s;
    }
    static std::size_t calculateSize(std::tuple<As...> const &data, std::array<std::string, N> const &nameList) {
        static_assert(N == sizeof...(As), "name list size must match tuple size");
        auto s = RunCBORSerializer<size_t>::calculateSize(sizeof...(As));
        s += bytedata_tuple_helper::runTupleCBORSizeCalculationWithNameListPiece<
            std::tuple<As...>
            , 0
            , As...
        >(data, nameList);
        return s;
    }
};
template <class... As, size_t N>
struct RunCBORSerializerWithNameList<std::shared_ptr<const std::tuple<As...>>, N> {
    static std::string apply(std::shared_ptr<const std::tuple<As...>> const &data, std::array<std::string, N> const &nameList) {
        if (!data) {
            return RunCBORSerializerWithNameList<std::tuple<As...>,N>::apply(
                std::tuple<As...> {}, nameList
            );
        } else {
            return RunCBORSerializerWithNameList<std::tuple<As...>,N>::apply(
                *data, nameList
            );
        }
    }
    static std::size_t apply(std::shared_ptr<const std::tuple<As...>> const &data, std::array<std::string, N> const &nameList, char *output) {
        static_assert(N == sizeof...(As), "name list size must match tuple size");
        if (!data) {
            return RunCBORSerializerWithNameList<std::tuple<As...>,N>::apply(
                std::tuple<As...> {}, nameList, output
            );
        } else {
            return RunCBORSerializerWithNameList<std::tuple<As...>,N>::apply(
                *data, nameList, output
            );
        }
    }
    static std::size_t calculateSize(std::shared_ptr<const std::tuple<As...>> const &data, std::array<std::string, N> const &nameList) {
        static_assert(N == sizeof...(As), "name list size must match tuple size");
        if (!data) {
            return RunCBORSerializerWithNameList<std::tuple<As...>,N>::calculateSize(
                std::tuple<As...> {}, nameList
            );
        } else {
            return RunCBORSerializerWithNameList<std::tuple<As...>,N>::calculateSize(
                *data, nameList
            );
        }
    }
};
template <class... As>
struct RunCBORDeserializer<std::tuple<As...>> {
    static std::optional<std::tuple<std::tuple<As...>,size_t>> apply(std::string_view const &data, size_t start) {
        if (data.length() < start+1) {
            return std::nullopt;
        }
        if ((static_cast<uint8_t>(data[start]) & (uint8_t) 0xe0) != 0x80) {
            return std::nullopt;
        }
        auto n = parseCBORUnsignedInt<size_t>(data, start);
        if (!n) {
            return std::nullopt;
        }
        if (std::get<0>(*n) > sizeof...(As)) {
            return std::nullopt;
        }
        size_t accumLen = std::get<1>(*n);

        std::tuple<As...> ret;
        if (!bytedata_tuple_helper::runTupleCBORDeserializerPiece<
            std::tuple<As...>
            , 0
            , As...
        >(std::get<0>(*n), ret, data, start+accumLen, accumLen)) {
            return std::nullopt;
        }
        return std::optional<std::tuple<std::tuple<As...>,size_t>> {
            std::tuple<std::tuple<As...>,size_t> {
                std::move(ret), accumLen
            }
        };
    }
    static std::optional<size_t> applyInPlace(std::tuple<As...> &output, std::string_view const &data, size_t start) {
        if (data.length() < start+1) {
            return std::nullopt;
        }
        if ((static_cast<uint8_t>(data[start]) & (uint8_t) 0xe0) != 0x80) {
            return std::nullopt;
        }
        auto n = parseCBORUnsignedInt<size_t>(data, start);
        if (!n) {
            return std::nullopt;
        }
        if (std::get<0>(*n) > sizeof...(As)) {
            return std::nullopt;
        }
        size_t accumLen = std::get<1>(*n);

        if (!bytedata_tuple_helper::runTupleCBORDeserializerInPlacePiece<
            std::tuple<As...>
            , 0
            , As...
        >(std::get<0>(*n), output, data, start+accumLen, accumLen)) {
            return std::nullopt;
        }
        return accumLen;
    }
};
template <class... As, size_t N>
struct RunCBORDeserializerWithNameList<std::tuple<As...>, N> {
    static std::optional<std::tuple<std::tuple<As...>,size_t>> apply(std::string_view const &data, size_t start, std::array<std::string, N> const &nameList) {
        static_assert(N == sizeof...(As), "name list size must match tuple size");
        std::array<std::string_view, N> names;
        for (std::size_t i=0; i<N; ++i) {
            names[i] = nameList[i];
        }
        return apply(data, start, bytedata_tuple_helper::CBORFieldLookup<std::tuple<As...>, false> {names});
    }
    static std::optional<std::tuple<std::tuple<As...>,size_t>> apply(
        std::string_view const &data, size_t start
        , bytedata_tuple_helper::CBORFieldLookup<std::tuple<As...>, false> const &lookup
    ) {

        if (data.length() < start+1) {
            return std::nullopt;
        }
        if ((static_cast<uint8_t>(data[start]) & (uint8_t) 0xe0) != 0xa0) {
            return std::nullopt;
        }
        auto n = parseCBORUnsignedInt<size_t>(data, start);
        if (!n) {
            return std::nullopt;
        }
        if (std::get<0>(*n) > sizeof...(As)) {
            return std::nullopt;
        }

        size_t accumLen = std::get<1>(*n);
        std::tuple<As...> ret;
        std::bitset<N> seen;
        for (size_t ii=0; ii<std::get<0>(*n); ++ii) {
            auto nm = bytedata_tuple_helper::parseCBORFieldName(data, start+accumLen);
            if (!nm) {
                return std::nullopt;
            }
            accumLen += std::get<1>(*nm);
            auto index = lookup.find(std::get<0>(*nm));
            if (!index) {
                return std::nullopt;
            }
            if (seen.test(*index)) {
                return std::nullopt;
            }
            if (!lookup.parsers[*index](
                ret, data, start+accumLen, accumLen
            )) {
                return std::nullopt;
            }
            seen.set(*index);
        }
        return std::optional<std::tuple<std::tuple<As...>,size_t>> {
            std::tuple<std::tuple<As...>,size_t> {
                std::move(ret), accumLen
            }
        };
    }
    static std::optional<size_t> applyInPlace(std::tuple<As...> &output, std::string_view const &data, size_t start, std::array<std::string, N> const &nameList) {
        static_assert(N == sizeof...(As), "name list size must match tuple size");
        std::array<std::string_view, N> names;
        for (std::size_t i=0; i<N; ++i) {
            names[i] = nameList[i];
        }
        return applyInPlace(output, data, start, bytedata_tuple_helper::CBORFieldLookup<std::tuple<As...>, true> {names});
    }
    static std::optional<size_t> applyInPlace(
        std::tuple<As...> &output, std::string_view const &data, size_t start
        , bytedata_tuple_helper::CBORFieldLookup<std::tuple<As...>, true> const &lookup
    ) {

        if (data.length() < start+1) {
            return std::nullopt;
        }
        if ((static_cast<uint8_t>(data[start]) & (uint8_t) 0xe0) != 0xa0) {
            return std::nullopt;
        }
        auto n = parseCBORUnsignedInt<size_t>(data, start);
        if (!n) {
            return std::nullopt;
        }
        if (std::get<0>(*n) > sizeof...(As)) {
            return std::nullopt;
        }

        size_t accumLen = std::get<1>(*n);
        std::bitset<N> seen;
        for (size_t ii=0; ii<std::get<0>(*n); ++ii) {
            auto nm = bytedata_tuple_helper::parseCBORFieldName(data, start+accumLen);
            if (!nm) {
                return std::nullopt;
            }
            accumLen += std::get<1>(*nm);
            auto index = lookup.find(std::get<0>(*nm));
            if (!index) {
                return std::nullopt;
            }
            if (seen.test(*index)) {
                return std::nullopt;
            }
            if (!lookup.parsers[*index](
                output, data, start+accumLen, accumLen
            )) {
                return std::nullopt;
            }
            seen.set(*index);
        }
        return accumLen;
    }
};
template <class... As, size_t N>
struct RunCBORDeserializerWithNameList<std::shared_ptr<const std::tuple<As...>>, N> {
    static std::optional<std::tuple<std::shared_ptr<const std::tuple<As...>>,size_t>> apply(std::string_view const &data, size_t start, std::array<std::string, N> const &nameList) {
        auto x = std::make_shared<std::tuple<As...>>();
        auto res = RunCBORDeserializerWithNameList<std::tuple<As...>,N>::applyInPlace(*x, data, start, nameList);
        if (!res) {
            return std::nullopt;
        }
        return std::tuple<std::shared_ptr<const std::tuple<As...>>,size_t> {
            std::const_pointer_cast<const std::tuple<As...>>(x)
            , *res
        };
    }
    static std::optional<size_t> applyInPlace(std::shared_ptr<const std::tuple<As...>> &output, std::string_view const &data, size_t start, std::array<std::string, N> const &nameList) {
        output.reset();
        auto x = std::make_shared<std::tuple<As...>>();
        auto res = RunCBORDeserializerWithNameList<std::tuple<As...>,N>::applyInPlace(*x, data, start, nameList);
        if (!res) {
            return std::nullopt;
        }
        output = std::const_pointer_cast<const std::tuple<As...>>(x);
        return *res;
    }
};
