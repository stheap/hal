file(READ "${IN}" page)
file(WRITE "${OUT}" "static const char* EDITOR_PAGE = R\"HTML(${page})HTML\";\n")
