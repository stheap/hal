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

set(GEN_DIR ${CMAKE_CURRENT_BINARY_DIR}/generated)

# the editor's web page, under src/page
add_subdirectory(src/page)

# Castle's documentation, embedded from src/docs/castle-docs.md for 'hal docs'
add_custom_command(
  OUTPUT ${GEN_DIR}/castle_docs.hpp
  COMMAND ${CMAKE_COMMAND} -DIN=${CMAKE_CURRENT_SOURCE_DIR}/src/docs/castle-docs.md
          -DOUT=${GEN_DIR}/castle_docs.hpp -DVAR=CASTLE_DOCS -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/embed.cmake
  DEPENDS src/docs/castle-docs.md cmake/embed.cmake
  VERBATIM)
add_custom_target(castle_docs DEPENDS ${GEN_DIR}/castle_docs.hpp)

# XLoader: the Castle web player core loader, its own library under src/xl
add_subdirectory(src/xl)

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
  src/cmd/me.cpp
  src/cmd/session.cpp
  src/cmd/vis.cpp
  src/cmd/thumb.cpp
  src/cmd/inspect.cpp
  src/cmd/fp.cpp
  src/cmd/grep.cpp
  src/cmd/docs.cpp
  src/cmd/udev.cpp
  src/core/rules.cpp
  src/audio/hph.cpp
  src/editor/server.cpp
  src/main.cpp)
add_dependencies(hal editor_page castle_docs)
target_include_directories(hal PRIVATE src ${GEN_DIR})
target_precompile_headers(hal PRIVATE src/common.hpp)
target_link_libraries(hal PRIVATE CURL::libcurl nlohmann_json::nlohmann_json Threads::Threads xloader ${CMAKE_DL_LIBS})

install(TARGETS hal RUNTIME DESTINATION bin)
