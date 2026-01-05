add_library(moduleB STATIC
    src/moduleB/backend.c
    src/moduleB/load_balance.c
    src/moduleB/proxy_interface.c
)
set_source_files_properties(
    src/moduleB/backend.c
    src/moduleB/load_balance.c
    src/moduleB/proxy_interface.c
    PROPERTIES LANGUAGE C
)
target_compile_features(moduleB PRIVATE c_std_11)
target_include_directories(moduleB PRIVATE
    ${CMAKE_SOURCE_DIR}/include
    ${CMAKE_SOURCE_DIR}/src/include
)

add_executable(moduleBC
    src/main.cpp
    src/moduleC/moduleC.cpp
)
target_include_directories(moduleBC PRIVATE
    ${CMAKE_SOURCE_DIR}/include
    ${CMAKE_SOURCE_DIR}/src/include
)
target_link_libraries(moduleBC PRIVATE moduleB pthread)
