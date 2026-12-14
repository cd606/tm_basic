named_cbor_lookup_test = executable(
  'named_cbor_lookup_test',
  'NamedCBORLookupTest.cpp',
  include_directories : inc,
  dependencies : common_deps
)
test('named_cbor_lookup', named_cbor_lookup_test)

named_cbor_lookup_benchmark = executable(
  'named_cbor_lookup_benchmark',
  'NamedCBORLookupBenchmark.cpp',
  include_directories : inc,
  dependencies : common_deps,
  build_by_default : false
)
benchmark('named_cbor_lookup', named_cbor_lookup_benchmark)

subdir('shared_pool')
