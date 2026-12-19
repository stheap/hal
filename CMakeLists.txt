cmake_minimum_required(VERSION 3.16)
project(hal LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

find_package(CURL REQUIRED)
find_package(nlohmann_json 3 REQUIRED)
find_package(Threads REQUIRED)

# the editor page is kept as real HTML and embedded at build time
set(GEN_DIR ${CMAKE_CURRENT_BINARY_DIR}/generated)
add_custom_command(
  OUTPUT ${GEN_DIR}/editor_page.hpp
  COMMAND ${CMAKE_COMMAND} -DIN=${CMAKE_CURRENT_SOURCE_DIR}/src/editor/page.html
          -DOUT=${GEN_DIR}/editor_page.hpp -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/embed.cmake
  DEPENDS src/editor/page.html cmake/embed.cmake
  VERBATIM)

add_executable(hal
  src/core/config.cpp
  src/core/util.cpp
  src/core/ui.cpp
  src/core/parallel.cpp
  src/core/files.cpp
  src/net/http.cpp
  src/net/api.cpp
  src/net/auth.cpp
  src/net/castle.cpp
  src/repo/nicks.cpp
  src/repo/workspace.cpp
  src/repo/sync.cpp
  src/repo/history.cpp
  src/cmd/clone.cpp
  src/cmd/deck.cpp
  src/cmd/card.cpp
  src/cmd/cd.cpp
  src/cmd/history.cpp
  src/cmd/push.cpp
  src/cmd/dev.cpp
  src/cmd/shell.cpp
  src/cmd/thumb.cpp
  src/cmd/inspect.cpp
  src/cmd/fp.cpp
  src/cmd/grep.cpp
  src/core/rules.cpp
  src/editor/server.cpp
  src/main.cpp
  ${GEN_DIR}/editor_page.hpp)
target_include_directories(hal PRIVATE src ${GEN_DIR})
target_precompile_headers(hal PRIVATE src/common.hpp)
target_link_libraries(hal PRIVATE CURL::libcurl nlohmann_json::nlohmann_json Threads::Threads readline)

install(TARGETS hal RUNTIME DESTINATION bin)
