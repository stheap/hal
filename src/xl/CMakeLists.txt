# XLoader (XL): hal's loader for Castle's public web player core, built as its own static library.
# The two pages it serves are kept as real HTML in pages/ and embedded at build time.
foreach(page probe play)
  string(TOUPPER ${page} PAGE_UP)
  add_custom_command(
    OUTPUT ${GEN_DIR}/xl_${page}_page.hpp
    COMMAND ${CMAKE_COMMAND} -DIN=${CMAKE_CURRENT_SOURCE_DIR}/pages/${page}.html
            -DOUT=${GEN_DIR}/xl_${page}_page.hpp -DVAR=XL_${PAGE_UP}_PAGE
            -P ${PROJECT_SOURCE_DIR}/cmake/embed.cmake
    DEPENDS pages/${page}.html ${PROJECT_SOURCE_DIR}/cmake/embed.cmake
    VERBATIM)
endforeach()

add_library(xloader STATIC
  cdn.cpp
  cache.cpp
  routes.cpp
  cmd.cpp
  log.cpp
  ${GEN_DIR}/xl_probe_page.hpp
  ${GEN_DIR}/xl_play_page.hpp)
target_include_directories(xloader PUBLIC ${PROJECT_SOURCE_DIR}/src PRIVATE ${GEN_DIR})
target_link_libraries(xloader PUBLIC CURL::libcurl nlohmann_json::nlohmann_json Threads::Threads)
