# protobuf v36.2 (C++ runtime 7.36.2): the runtime, built from source, and
# protoc from the same release, prebuilt for the host. Generated headers
# refuse to compile against any other runtime version, so the two pins move
# together.

if(CMAKE_HOST_WIN32)
	set(_protoc_host win64)
	set(_protoc_sha256 f0c128dc0d8492eceece83bb459a4c0e316764b929ffbf1aa416357fd644edd3)
elseif(CMAKE_HOST_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_HOST_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64)$")
	set(_protoc_host linux-x86_64)
	set(_protoc_sha256 121f6c7afe1d4d0e3ea6aab9432038599250134cbf4474cb1167d2c7decd4278)
else()
	message(FATAL_ERROR "No protoc 36.2 is pinned for a "
		"${CMAKE_HOST_SYSTEM_NAME} ${CMAKE_HOST_SYSTEM_PROCESSOR} host")
endif()

CPMAddPackage(
	NAME protoc
	URL https://github.com/protocolbuffers/protobuf/releases/download/v36.2/protoc-36.2-${_protoc_host}.zip
	URL_HASH SHA256=${_protoc_sha256}
	DOWNLOAD_ONLY YES)

# WITH_PROTOC makes protobuf use that protoc instead of building one, which is
# also how a cross build (Android) gets a protoc that runs on the host.
CPMAddPackage(
	NAME protobuf
	URL https://github.com/protocolbuffers/protobuf/archive/2c74169b34066ceb8ddb6b882fcb3fb32d737a55.tar.gz
	URL_HASH SHA256=ef957adfc3ec0e2794031697e6a94bbc213103cead96c26a1fccb0dbdadd3404
	EXCLUDE_FROM_ALL YES
	SYSTEM YES
	OPTIONS
		"WITH_PROTOC ${protoc_SOURCE_DIR}/bin/protoc${CMAKE_HOST_EXECUTABLE_SUFFIX}"
		"protobuf_BUILD_TESTS OFF"
		"protobuf_INSTALL OFF"
		"protobuf_BUILD_LIBUPB OFF"
		"protobuf_WITH_ZLIB OFF"
		"protobuf_MSVC_STATIC_RUNTIME ${ICARUS_PROTOCOL_STATIC_RUNTIME}")
