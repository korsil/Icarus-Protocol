# Copies clang's ASan runtime next to an executable that loads it, ahead of
# PATH, where vcvars64 puts MSVC's own runtime of that name. In the ninja
# tree that is every executable of the Asan configuration; in the fuzz tree,
# every one, since the whole tree instruments.

function(icarus_protocol_copy_asan_runtime target)
	if(NOT ICARUS_PROTOCOL_ASAN_RUNTIME_DIR
	   AND NOT ICARUS_PROTOCOL_FUZZ_RUNTIME_DIR)
		return()
	endif()
	if(ICARUS_PROTOCOL_ASAN_RUNTIME_DIR)
		set(_dir "${ICARUS_PROTOCOL_ASAN_RUNTIME_DIR}")
	else()
		set(_dir "${ICARUS_PROTOCOL_FUZZ_RUNTIME_DIR}")
	endif()
	add_custom_command(TARGET ${target} POST_BUILD
		COMMAND "$<IF:$<OR:$<CONFIG:Asan>,$<BOOL:${ICARUS_PROTOCOL_FUZZ}>>,${CMAKE_COMMAND};-E;copy_if_different;${_dir}/clang_rt.asan_dynamic-x86_64.dll;$<TARGET_FILE_DIR:${target}>,${CMAKE_COMMAND};-E;true>"
		COMMAND_EXPAND_LISTS
		VERBATIM)
endfunction()
