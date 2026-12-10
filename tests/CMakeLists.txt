add_executable(parser_test parser_tests.cpp)
target_include_directories(parser_test
PRIVATE
    ../src
    ../vendor
)
target_sources(parser_test
PRIVATE
    ../src/parser.cpp
)
add_test(NAME PARSER_TEST COMMAND parser_test)