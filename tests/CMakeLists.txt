# One doctest executable. Each test case becomes a CTest test named
# "IcarusProtocol.Tests: <case>", labelled with its doctest test suite
# (Discover.cmake).

file(GLOB _sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp"
	"${CMAKE_CURRENT_SOURCE_DIR}/*.h")
add_executable(IcarusProtocol.Tests ${_sources})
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
	"ICARUS_PROTOCOL_SCRATCH=\"${CMAKE_CURRENT_BINARY_DIR}/scratch/$<CONFIG>\"")
icarus_protocol_warnings(IcarusProtocol.Tests)

if(ICARUS_PROTOCOL_ASAN_RUNTIME_DIR)
	# The runtime goes next to the executable, ahead of PATH, where vcvars64
	# puts MSVC's own ASan runtime of the same name. Listing the cases runs
	# the executable, so this comes first.
	add_custom_command(TARGET IcarusProtocol.Tests POST_BUILD
		COMMAND "$<IF:$<CONFIG:Asan>,${CMAKE_COMMAND};-E;copy_if_different;${ICARUS_PROTOCOL_ASAN_RUNTIME_DIR}/clang_rt.asan_dynamic-x86_64.dll;$<TARGET_FILE_DIR:IcarusProtocol.Tests>,${CMAKE_COMMAND};-E;true>"
		COMMAND_EXPAND_LISTS
		VERBATIM)
endif()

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
