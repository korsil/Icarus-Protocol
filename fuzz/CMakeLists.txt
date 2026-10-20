# The fuzz targets and the corpus replay. Both run the harness in Harness.h,
# so a finding enters the corpus once and every check replays it.

set(_corpus "${PROJECT_SOURCE_DIR}/fuzz/corpus")

# The replay driver has no libFuzzer. check builds it in the ninja tree and
# ctest runs it under ASan, labelled unit like every other case.
add_executable(IcarusProtocol.Replay Replay.cpp)
target_link_libraries(IcarusProtocol.Replay PRIVATE Icarus::Protocol)
icarus_protocol_warnings(IcarusProtocol.Replay)

set(_replay_test "IcarusProtocol.Replay: the fuzz corpus replays")
add_test(NAME "${_replay_test}" COMMAND IcarusProtocol.Replay "${_corpus}")
set_tests_properties("${_replay_test}" PROPERTIES LABELS unit)

icarus_protocol_copy_asan_runtime(IcarusProtocol.Replay)

if(ICARUS_PROTOCOL_FUZZ)
	# libFuzzer's runtime brings its own main, so it links only into the
	# targets that want it; tree-wide it would clash with doctest's main
	# and the replay's.
	add_executable(IcarusProtocol.FuzzClientDecode ClientDecode.cpp)
	add_executable(IcarusProtocol.FuzzServerDecode ServerDecode.cpp)
	foreach(_target IcarusProtocol.FuzzClientDecode
	             IcarusProtocol.FuzzServerDecode)
		target_link_libraries(${_target}
			PRIVATE Icarus::Protocol absl::log_globals)
		if(MSVC)
			target_link_options(${_target} PRIVATE
				"-wholearchive:${ICARUS_PROTOCOL_FUZZ_RUNTIME_DIR}/clang_rt.fuzzer-x86_64.lib")
		else()
			target_link_options(${_target} PRIVATE -fsanitize=fuzzer)
		endif()
		icarus_protocol_copy_asan_runtime(${_target})
		icarus_protocol_warnings(${_target})
	endforeach()
endif()
