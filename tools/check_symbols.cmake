###############################################################################
# \author (c) Marco Paland (info@paland.com)
#             2026, paland consult, Hannover, Germany
#
# \license The MIT License (MIT)
#
# \brief Check the undefined symbols of an object file of the svg renderer
# The renderer uses no heap, no math library and no other library function. The
# only symbols it may refer to are helpers which the compiler itself creates:
# the copy and the clearing of memory, the stack protector and the handler of
# the pure virtual function of the output.
#
# usage: cmake -DNM=<nm> -DOBJECT=<object file> -P check_symbols.cmake
#
###############################################################################

execute_process(COMMAND ${NM} -u ${OBJECT} OUTPUT_VARIABLE output RESULT_VARIABLE result)
if(NOT result EQUAL 0)
  message(FATAL_ERROR "nm failed for ${OBJECT}")
endif()

string(REPLACE "\n" ";" lines "${output}")
set(bad "")
foreach(line ${lines})
  string(REGEX REPLACE "^ *[Uwv] +" "" symbol "${line}")
  string(STRIP "${symbol}" symbol)
  if(symbol AND NOT symbol MATCHES "^_*(memcpy|memset|memmove|_GLOBAL_OFFSET_TABLE_|__stack_chk_fail|__stack_chk_guard|__cxa_pure_virtual|___chkstk_ms|__chkstk)$"
     AND NOT symbol MATCHES "^_*(aeabi|u?div|u?mod|ashl|ashr|lshr|mul)[a-z0-9_]*$")
    list(APPEND bad "${symbol}")
  endif()
endforeach()

if(bad)
  message(FATAL_ERROR "the renderer refers to symbols which are not allowed: ${bad}")
endif()
message(STATUS "the renderer refers to no library function")
