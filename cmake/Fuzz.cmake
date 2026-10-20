# The fuzz tree, which the fuzz preset configures: every target instrumented
# for libFuzzer and AddressSanitizer, protobuf and abseil included, on the
# static CRT the preset sets. CMake links through lld-link, which ignores
# -fsanitize, so clang-cl's own runtime set is named here instead: the
# dynamic ASan runtime with the static-CRT thunk, /DEBUG for symbols, and
# /OPT:NOICF, since folding instrumented functions merges their coverage.
# The MSVC STL's container annotations don't survive clang-cl instrumenting
# them, so they go off.

add_compile_options(-fsanitize=fuzzer-no-link,address)
add_compile_definitions(_DISABLE_STL_ANNOTATION)

if(MSVC)
	execute_process(COMMAND "${CMAKE_CXX_COMPILER}" --print-resource-dir
		OUTPUT_VARIABLE _resource_dir OUTPUT_STRIP_TRAILING_WHITESPACE
		COMMAND_ERROR_IS_FATAL ANY)
	file(TO_CMAKE_PATH "${_resource_dir}/lib/windows"
		ICARUS_PROTOCOL_FUZZ_RUNTIME_DIR)
	add_link_options(
		"${ICARUS_PROTOCOL_FUZZ_RUNTIME_DIR}/clang_rt.asan_dynamic-x86_64.lib"
		"-wholearchive:${ICARUS_PROTOCOL_FUZZ_RUNTIME_DIR}/clang_rt.asan_static_runtime_thunk-x86_64.lib"
		# Symbols for ASan's reports.
		/DEBUG
		/OPT:NOICF)
endif()
