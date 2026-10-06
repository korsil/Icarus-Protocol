# The Asan configuration, which the ninja preset adds next to Debug and
# Release: Release with AddressSanitizer on every target in the tree.
# protobuf's headers change under ASan, so protobuf and abseil have to be
# instrumented as well; instrumented generated code against a plain runtime
# crashes. ASan needs the release CRT, which every config but Debug uses.

foreach(_lang IN ITEMS C CXX)
	set(CMAKE_${_lang}_FLAGS_ASAN "${CMAKE_${_lang}_FLAGS_RELEASE}")
endforeach()
foreach(_kind IN ITEMS EXE SHARED MODULE STATIC)
	set(CMAKE_${_kind}_LINKER_FLAGS_ASAN "${CMAKE_${_kind}_LINKER_FLAGS_RELEASE}")
endforeach()

add_compile_options($<$<CONFIG:Asan>:-fsanitize=address>)

if(MSVC)
	# CMake links through lld-link, which ignores -fsanitize, so the runtime
	# clang-cl would add is named here.
	execute_process(COMMAND "${CMAKE_CXX_COMPILER}" --print-resource-dir
		OUTPUT_VARIABLE _resource_dir OUTPUT_STRIP_TRAILING_WHITESPACE
		COMMAND_ERROR_IS_FATAL ANY)
	file(TO_CMAKE_PATH "${_resource_dir}/lib/windows" ICARUS_PROTOCOL_ASAN_RUNTIME_DIR)
	add_link_options(
		"$<$<CONFIG:Asan>:${ICARUS_PROTOCOL_ASAN_RUNTIME_DIR}/clang_rt.asan_dynamic-x86_64.lib>"
		$<$<CONFIG:Asan>:-include:__asan_seh_interceptor>
		"$<$<CONFIG:Asan>:-wholearchive:${ICARUS_PROTOCOL_ASAN_RUNTIME_DIR}/clang_rt.asan_dynamic_runtime_thunk-x86_64.lib>"
		# Symbols for ASan's reports.
		$<$<CONFIG:Asan>:/DEBUG>
		# With /OPT:ICF, lld-link folds a string literal into the tail of
		# another one's redzone, and ASan reports reading it as an overflow.
		$<$<CONFIG:Asan>:/OPT:NOICF>)
else()
	add_link_options($<$<CONFIG:Asan>:-fsanitize=address>)
endif()
