# usage: cmake -DIN=<file> -DOUT=<header> [-DVAR=<name>] -P embed.cmake
if(NOT VAR)
  set(VAR EDITOR_PAGE)
endif()
file(READ "${IN}" page)
# @@name@@ is replaced by the file of that name next to IN
get_filename_component(dir "${IN}" DIRECTORY)
foreach(part style.css core.js rules.js app.js)
  if(EXISTS "${dir}/${part}")
    file(READ "${dir}/${part}" body)
    string(REPLACE "@@${part}@@" "${body}" page "${page}")
  endif()
endforeach()
file(WRITE "${OUT}" "static const char* ${VAR} = R\"HTML(${page})HTML\";\n")
