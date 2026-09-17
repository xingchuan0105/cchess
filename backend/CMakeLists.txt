add_library(cchess_core STATIC
    src/board.cpp
    src/movegen.cpp
    src/rules.cpp
    src/subprocess.cpp
    src/ucci.cpp
    src/engine_pool.cpp
)
target_include_directories(cchess_core PUBLIC include)
target_compile_options(cchess_core PRIVATE -Wall -Wextra -Wpedantic)

# 残局分析命令行工具 (需外部 UCI 引擎, 默认 ./engine/pikafish)
add_executable(analyze src/analyze_cli.cpp)
target_link_libraries(analyze PRIVATE cchess_core)

# HTTP + SSE 分析服务
find_package(nlohmann_json REQUIRED)
add_executable(server src/server.cpp)
target_link_libraries(server PRIVATE cchess_core)
target_link_libraries(server PRIVATE cpp-httplib nlohmann_json::nlohmann_json pthread)

if(CCHESS_BUILD_TESTS)
    add_executable(test_rules tests/test_rules.cpp)
    target_link_libraries(test_rules PRIVATE cchess_core)
    add_test(NAME test_rules COMMAND test_rules)
endif()
