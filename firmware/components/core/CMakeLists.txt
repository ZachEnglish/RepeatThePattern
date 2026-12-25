idf_component_register(SRC_DIRS "." "games" INCLUDE_DIRS ".")
target_compile_options(${COMPONENT_LIB} PRIVATE -Wall -Wextra)
