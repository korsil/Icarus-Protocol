# Lists the test cases of a doctest executable and writes the CTest file that
# registers them, one test per case, labelled with the case's doctest test
# suite. The executable's POST_BUILD step runs it for the config just built:
#
#   cmake -DEXECUTABLE=<path> -DPREFIX=<name> -DOUTPUT=<file> -P Discover.cmake
#
# A case outside the label suites fails the build, naming it.

set(_labels unit)
# doctest passes a run whose filter matched no case; a test that ran nothing
# must not read as a pass.
set(_ran_nothing [=[\[doctest\] test cases: +0 \|]=])

function(_list_cases out)
	execute_process(
		COMMAND "${EXECUTABLE}" --list-test-cases --no-intro ${ARGN}
		OUTPUT_VARIABLE _output
		ERROR_VARIABLE _output
		RESULT_VARIABLE _result)
	if(NOT _result EQUAL 0)
		message(FATAL_ERROR
			"${EXECUTABLE} --list-test-cases ${ARGN} failed (${_result}):\n${_output}")
	endif()
	# Between doctest's own [doctest] lines and separators, one name per line.
	string(REPLACE "\r" "" _output "${_output}")
	string(REPLACE "\n" ";" _lines "${_output}")
	set(_cases "")
	foreach(_line IN LISTS _lines)
		if(NOT _line STREQUAL "" AND NOT _line MATCHES "^(\\[doctest\\] |=+$)")
			list(APPEND _cases "${_line}")
		endif()
	endforeach()
	set(${out} "${_cases}" PARENT_SCOPE)
endfunction()

_list_cases(_unlabelled)
set(_script "")
foreach(_label IN LISTS _labels)
	_list_cases(_cases --test-suite=${_label})
	foreach(_case IN LISTS _cases)
		list(REMOVE_ITEM _unlabelled "${_case}")
		# doctest splits a filter at its commas.
		string(REPLACE "," "\\," _filter "${_case}")
		set(_name "${PREFIX}: ${_case}")
		string(APPEND _script
			"add_test([==[${_name}]==] [==[${EXECUTABLE}]==] [==[--test-case=${_filter}]==])\n"
			"set_tests_properties([==[${_name}]==] PROPERTIES LABELS ${_label}\n"
			"	FAIL_REGULAR_EXPRESSION [==[${_ran_nothing}]==])\n")
	endforeach()
endforeach()

if(_unlabelled)
	# Every line starts with a space, so CMake prints the message verbatim,
	# with the names right under the heading.
	list(JOIN _unlabelled "\n   " _unlabelled)
	list(JOIN _labels ", " _labels)
	message(FATAL_ERROR " ${PREFIX}: test cases outside the test suites "
		"${_labels}, which CTest takes as labels:\n   ${_unlabelled}")
endif()
file(WRITE "${OUTPUT}" "${_script}")
