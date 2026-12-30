# SPDX-License-Identifier: BSD-2-Clause

# A test that builds TARGET in this build's own directory and, where REFUSAL is
# given, passes by the build's saying it.  Two builds at once in one directory
# write one Ninja log and one library, so these tests take turns, while the
# others run beside them.
function(smlm_building_test name target)
	add_test(NAME ${name} COMMAND ${CMAKE_COMMAND}
	    --build ${CMAKE_BINARY_DIR} --target ${target})
	set_tests_properties(${name} PROPERTIES
	    RESOURCE_LOCK smlm_build_directory)
	if(ARGC GREATER 2)
		set_tests_properties(${name} PROPERTIES
		    PASS_REGULAR_EXPRESSION "${ARGV2}")
	endif()
endfunction()
