cmake_minimum_required(VERSION 3.25)

project(IcarusProtocol LANGUAGES C CXX)

# abseil needs one C++ standard across a build (its *_ordering types alias the
# std:: ones only from C++20), so protobuf, abseil and this library take the
# consumer's: C++20 in ReIcarus, C++17 in the server and standalone.
if(NOT DEFINED CMAKE_CXX_STANDARD)
	set(CMAKE_CXX_STANDARD 17)
endif()
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(PROJECT_IS_TOP_LEVEL)
	if(CMAKE_GENERATOR MATCHES "Ninja")
		find_program(SCCACHE sccache)
		if(SCCACHE)
			set(CMAKE_C_COMPILER_LAUNCHER "${SCCACHE}")
			set(CMAKE_CXX_COMPILER_LAUNCHER "${SCCACHE}")
		endif()
	endif()
	if("Asan" IN_LIST CMAKE_CONFIGURATION_TYPES)
		include(cmake/Asan.cmake)
	endif()
	# The fuzz tree instruments every target, so this comes before the
	# dependencies, which then take the same flags.
	option(ICARUS_PROTOCOL_FUZZ
		"Build the libFuzzer targets, with every target instrumented (the fuzz preset)"
		OFF)
	if(ICARUS_PROTOCOL_FUZZ)
		include(cmake/Fuzz.cmake)
	endif()
	include(cmake/AsanRuntime.cmake)
endif()

# One source cache per user, shared with ReIcarus and the server, so a pin
# downloads once per machine. Not under %LOCALAPPDATA%, where MSBuild takes
# custom-build inputs as changed on every build.
if(NOT DEFINED CPM_SOURCE_CACHE AND NOT DEFINED ENV{CPM_SOURCE_CACHE})
	if(DEFINED ENV{XDG_CACHE_HOME})
		set(_cache "$ENV{XDG_CACHE_HOME}")
	elseif(CMAKE_HOST_WIN32)
		set(_cache "$ENV{USERPROFILE}/.cache")
	else()
		set(_cache "$ENV{HOME}/.cache")
	endif()
	file(TO_CMAKE_PATH "${_cache}/CPM" _cache)
	set(CPM_SOURCE_CACHE "${_cache}" CACHE PATH "Directory to download CPM dependencies")
endif()
include(cmake/CPM.cmake)

# protobuf and abseil each pick an MSVC runtime of their own. They take the
# one this build uses, or the link fails on a RuntimeLibrary mismatch.
if(CMAKE_MSVC_RUNTIME_LIBRARY AND NOT CMAKE_MSVC_RUNTIME_LIBRARY MATCHES "DLL")
	set(ICARUS_PROTOCOL_STATIC_RUNTIME ON)
else()
	set(ICARUS_PROTOCOL_STATIC_RUNTIME OFF)
endif()
include(cmake/deps/abseil.cmake)
include(cmake/deps/protobuf.cmake)

# Our targets build with these; dependencies keep their own flags.
function(icarus_protocol_warnings target)
	if(MSVC)
		target_compile_options(${target} PRIVATE /W4)
	else()
		target_compile_options(${target} PRIVATE -Wall -Wextra)
	endif()
	set_target_properties(${target} PROPERTIES COMPILE_WARNING_AS_ERROR ON)
endfunction()

# The C++ code for the schema, generated at build time and never committed.
# protoc runs with -I proto, so the schema files are icarus/protocol/... on
# every machine.
set(_schema_dir "${CMAKE_CURRENT_SOURCE_DIR}/proto")
set(_generated_dir "${CMAKE_CURRENT_BINARY_DIR}/generated")
set(_schema
	icarus/protocol/common.proto
	icarus/protocol/options.proto
	icarus/protocol/client.proto
	icarus/protocol/server.proto)
set(_schema_files "")
set(_generated "")
foreach(_file IN LISTS _schema)
	string(REGEX REPLACE "\\.proto$" "" _stem "${_file}")
	list(APPEND _schema_files "${_schema_dir}/${_file}")
	list(APPEND _generated "${_generated_dir}/${_stem}.pb.h" "${_generated_dir}/${_stem}.pb.cc")
endforeach()
# protoc also writes the schema's descriptor set, whose hash is the protocol
# version. Without --include_imports and --include_source_info, the set leaves
# out the google/protobuf imports and the comments.
set(_descriptor_set "${CMAKE_CURRENT_BINARY_DIR}/schema.binpb")
add_custom_command(
	OUTPUT ${_generated} "${_descriptor_set}"
	COMMAND "${CMAKE_COMMAND}" -E make_directory "${_generated_dir}"
	COMMAND protobuf::protoc -I "${_schema_dir}" "--cpp_out=${_generated_dir}"
		"--descriptor_set_out=${_descriptor_set}" ${_schema}
	DEPENDS ${_schema_files} "$<TARGET_FILE:protobuf::protoc>"
	COMMENT "Generating the C++ code for the protocol schema"
	VERBATIM)
set(_version_header "${_generated_dir}/icarus/protocol/Version.h")
add_custom_command(
	OUTPUT "${_version_header}"
	COMMAND "${CMAKE_COMMAND}" "-DDESCRIPTOR_SET=${_descriptor_set}"
		"-DOUTPUT=${_version_header}" -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/ProtocolVersion.cmake"
	DEPENDS "${_descriptor_set}" "${CMAKE_CURRENT_SOURCE_DIR}/cmake/ProtocolVersion.cmake"
	COMMENT "Hashing the protocol schema into the protocol version"
	VERBATIM)
list(APPEND _generated "${_version_header}")

set(_sources
	include/icarus/protocol/Codec.h
	src/Codec.cpp
	src/DescriptorName.h
	src/PhaseGate.cpp
	src/Rules.cpp
	src/Rules.h
	src/Trace.cpp
	${_generated})
add_library(IcarusProtocol STATIC ${_sources})
add_library(Icarus::Protocol ALIAS IcarusProtocol)
target_include_directories(IcarusProtocol PUBLIC
	"${CMAKE_CURRENT_SOURCE_DIR}/include"
	"${_generated_dir}")
# utf8_validity is protobuf's own UTF-8 check, which Encode runs before
# serializing.
target_link_libraries(IcarusProtocol
	PUBLIC protobuf::libprotobuf
	PRIVATE absl::log absl::strings utf8_validity)
icarus_protocol_warnings(IcarusProtocol)

if(PROJECT_IS_TOP_LEVEL AND CMAKE_CXX_STANDARD EQUAL 17)
	# ReIcarus builds the library as C++20 and the server as C++17, so the
	# check builds it both ways: this copy compiles the same sources and the
	# generated code as C++20, into objects nothing links. A link would mix
	# them with abseil built as C++17, whose *_ordering types differ.
	add_library(IcarusProtocol.Cxx20 OBJECT ${_sources})
	set_target_properties(IcarusProtocol.Cxx20 PROPERTIES CXX_STANDARD 20)
	target_include_directories(IcarusProtocol.Cxx20 PRIVATE
		"${CMAKE_CURRENT_SOURCE_DIR}/include"
		"${_generated_dir}")
	target_link_libraries(IcarusProtocol.Cxx20
		PRIVATE protobuf::libprotobuf absl::log absl::strings utf8_validity)
	icarus_protocol_warnings(IcarusProtocol.Cxx20)
endif()
# What the generated code warns on, which our flags would make errors. Its
# parse tables take offsetof of fields in classes that aren't standard-layout.
# Under cl.exe, its parse functions leave parameters such as tc_table and
# class_data unused (C4100), and a packed field passes its size_t byte size as
# an int (C4267). tests/ gives its own generated code the same.
set(_generated_options
	"$<$<CXX_COMPILER_ID:Clang,GNU>:-Wno-invalid-offsetof>"
	"$<$<CXX_COMPILER_ID:MSVC>:/wd4100>"
	"$<$<CXX_COMPILER_ID:MSVC>:/wd4267>")
set_source_files_properties(${_generated} PROPERTIES
	COMPILE_OPTIONS "${_generated_options}")
source_group(TREE "${_generated_dir}" PREFIX generated FILES ${_generated})

if(PROJECT_IS_TOP_LEVEL)
	include(cmake/deps/doctest.cmake)
	enable_testing()
	add_subdirectory(tests)
	add_subdirectory(fuzz)
endif()
