# One doctest executable. Each test case becomes a CTest test named
# "IcarusProtocol.Tests: <case>", labelled with its doctest test suite
# (Discover.cmake).

file(GLOB _sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp"
	"${CMAKE_CURRENT_SOURCE_DIR}/*.h")

# The tests' own schema, for the kinds of field no slice client packet has.
set(_test_schema icarus/protocol/test/values.proto)
set(_test_generated_dir "${CMAKE_CURRENT_BINARY_DIR}/generated")
set(_test_generated
	"${_test_generated_dir}/icarus/protocol/test/values.pb.h"
	"${_test_generated_dir}/icarus/protocol/test/values.pb.cc")
add_custom_command(
	OUTPUT ${_test_generated}
	COMMAND "${CMAKE_COMMAND}" -E make_directory "${_test_generated_dir}"
	COMMAND protobuf::protoc -I "${_schema_dir}" -I "${CMAKE_CURRENT_SOURCE_DIR}/proto"
		"--cpp_out=${_test_generated_dir}" ${_test_schema}
	DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/proto/${_test_schema}" ${_schema_files}
		"$<TARGET_FILE:protobuf::protoc>"
	COMMENT "Generating the C++ code for the tests' schema"
	VERBATIM)
set_source_files_properties(${_test_generated} PROPERTIES
	COMPILE_OPTIONS "${_generated_options}")
# Arena::Create returns from its if-constexpr branches before its fallback,
# which cl.exe reports in protobuf's arena.h as unreachable code (C4702). The
# compiler's back end raises it, so the /external:W0 that quiets protobuf's
# headers misses it.
set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/DecodeTests.cpp" PROPERTIES
	COMPILE_OPTIONS "$<$<CXX_COMPILER_ID:MSVC>:/wd4702>")

add_executable(IcarusProtocol.Tests ${_sources} ${_test_generated})
# The rules tests reach the codec's Rules, in src/, for the tests' schema,
# and the corpus test reads the corpus with fuzz/Corpus.h.
target_include_directories(IcarusProtocol.Tests PRIVATE
	"${_test_generated_dir}" "${PROJECT_SOURCE_DIR}/src" "${PROJECT_SOURCE_DIR}")
target_link_libraries(IcarusProtocol.Tests PRIVATE
	Icarus::Protocol doctest::doctest absl::log_sink absl::log_sink_registry)
# The standard headers rather than doctest's own declarations of std, so a
# failed check can print a std::string_view.
target_compile_definitions(IcarusProtocol.Tests PRIVATE DOCTEST_CONFIG_USE_STD_HEADERS)
# The version tests run protoc on the schema and on copies of it, each case in
# its own directory under scratch/<config>.
list(JOIN _schema " " _schema_arguments)
target_compile_definitions(IcarusProtocol.Tests PRIVATE
	"ICARUS_PROTOCOL_PROTOC=\"$<TARGET_FILE:protobuf::protoc>\""
	"ICARUS_PROTOCOL_CMAKE=\"${CMAKE_COMMAND}\""
	"ICARUS_PROTOCOL_SCHEMA_DIR=\"${_schema_dir}\""
	"ICARUS_PROTOCOL_SCHEMA=\"${_schema_arguments}\""
	"ICARUS_PROTOCOL_SCRATCH=\"${CMAKE_CURRENT_BINARY_DIR}/scratch/$<CONFIG>\""
	# The fuzz corpus test reads the committed seeds and, with
	# ICARUS_PROTOCOL_UPDATE_CORPUS set, rewrites them.
	"ICARUS_PROTOCOL_CORPUS=\"${PROJECT_SOURCE_DIR}/fuzz/corpus\"")
icarus_protocol_warnings(IcarusProtocol.Tests)

# The ASan runtime next to the executable, ahead of PATH, where vcvars64
# puts MSVC's own of that name, in the Asan configuration and in the fuzz
# tree. Listing the cases runs the executable, so this comes first.
icarus_protocol_copy_asan_runtime(IcarusProtocol.Tests)

# Listed per config: one list for all configs would let ctest -C Debug run
# the executable of whichever config was built last.
set(_list "${CMAKE_CURRENT_BINARY_DIR}/IcarusProtocol.Tests")
set_property(TARGET IcarusProtocol.Tests APPEND PROPERTY LINK_DEPENDS
	"${CMAKE_CURRENT_SOURCE_DIR}/Discover.cmake")
add_custom_command(TARGET IcarusProtocol.Tests POST_BUILD
	COMMAND "${CMAKE_COMMAND}"
		"-DEXECUTABLE=$<TARGET_FILE:IcarusProtocol.Tests>"
		"-DPREFIX=IcarusProtocol.Tests"
		"-DOUTPUT=${_list}-$<CONFIG>.cmake"
		-P "${CMAKE_CURRENT_SOURCE_DIR}/Discover.cmake"
	BYPRODUCTS "${_list}-$<CONFIG>.cmake"
	VERBATIM)
# A config that isn't built yet shows up as one failing test rather than as
# no tests.
file(WRITE "${_list}.cmake"
	"if(EXISTS \"${_list}-\${CTEST_CONFIGURATION_TYPE}.cmake\")\n"
	"	include(\"${_list}-\${CTEST_CONFIGURATION_TYPE}.cmake\")\n"
	"else()\n"
	"	add_test([==[IcarusProtocol.Tests: not built]==] IcarusProtocol.Tests-not-built)\n"
	"	set_tests_properties([==[IcarusProtocol.Tests: not built]==] PROPERTIES LABELS unit)\n"
	"endif()\n")
set_property(DIRECTORY APPEND PROPERTY TEST_INCLUDE_FILES "${_list}.cmake")
