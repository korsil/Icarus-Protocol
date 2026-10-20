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

if(ICARUS_PROTOCOL_ASAN_RUNTIME_DIR)
	# The runtime goes next to the executable, ahead of PATH, where vcvars64
	# puts MSVC's own ASan runtime of the same name.
	add_custom_command(TARGET IcarusProtocol.Replay POST_BUILD
		COMMAND "$<IF:$<CONFIG:Asan>,${CMAKE_COMMAND};-E;copy_if_different;${ICARUS_PROTOCOL_ASAN_RUNTIME_DIR}/clang_rt.asan_dynamic-x86_64.dll;$<TARGET_FILE_DIR:IcarusProtocol.Replay>,${CMAKE_COMMAND};-E;true>"
		COMMAND_EXPAND_LISTS
		VERBATIM)
endif()
