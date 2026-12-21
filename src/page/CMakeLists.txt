# The editor page, kept as real HTML/CSS/JS and embedded into one header at build time.
add_custom_command(
  OUTPUT ${GEN_DIR}/editor_page.hpp
  COMMAND ${CMAKE_COMMAND} -DIN=${CMAKE_CURRENT_SOURCE_DIR}/page.html
          -DOUT=${GEN_DIR}/editor_page.hpp -P ${PROJECT_SOURCE_DIR}/cmake/embed.cmake
  DEPENDS page.html style.css core.js rules.js app.js ${PROJECT_SOURCE_DIR}/cmake/embed.cmake
  VERBATIM)
add_custom_target(editor_page DEPENDS ${GEN_DIR}/editor_page.hpp)
