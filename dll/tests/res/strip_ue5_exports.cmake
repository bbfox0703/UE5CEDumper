# proxy_forward_test's fixtures are linked with the proxies' own export maps, less the dumper's exports, which are not
# in them: cmake -DIN=<ProxyX.def> -DOUT=<file> -P strip_ue5_exports.cmake
file(STRINGS "${IN}" _lines)
set(_out "")
foreach(_l IN LISTS _lines)
    if(NOT _l MATCHES "^[ \t]*(UE5_|g_[A-Za-z])" AND NOT _l MATCHES "^[ \t]*;")
        string(APPEND _out "${_l}\n")
    endif()
endforeach()
file(WRITE "${OUT}" "${_out}")
