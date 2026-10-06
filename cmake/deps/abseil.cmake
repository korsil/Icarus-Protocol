# 20250512.1, the abseil that protobuf v36.2 pins. Declared ahead of protobuf,
# which then builds against it instead of fetching its own.
CPMAddPackage(
	NAME abseil
	URL https://github.com/abseil/abseil-cpp/archive/76bb24329e8bf5f39704eb10d21b9a80befa7c81.tar.gz
	URL_HASH SHA256=ed8f7d9f39139c449e79fd19765e23c96fdb774172d32d191323d3e3ea06e5ff
	EXCLUDE_FROM_ALL YES
	SYSTEM YES
	OPTIONS
		"ABSL_PROPAGATE_CXX_STD ON"
		"ABSL_MSVC_STATIC_RUNTIME ${ICARUS_PROTOCOL_STATIC_RUNTIME}")
