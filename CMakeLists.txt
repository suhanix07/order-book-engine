cmake_minimum_required(VERSION 3.16)
project(order_book_engine CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
add_compile_options(-Wall)
find_package(Threads REQUIRED)
enable_testing()

add_executable(test_book tests/test_book.cpp)
add_test(NAME book COMMAND test_book)

add_executable(test_spsc tests/test_spsc.cpp)
target_link_libraries(test_spsc Threads::Threads)
add_test(NAME spsc COMMAND test_spsc)

# wal_test prints PASS/FAIL lines but always exits 0, so ctest watches for "FAIL"
add_executable(wal_test wal_test.cpp)
add_test(NAME wal COMMAND wal_test)
set_tests_properties(wal PROPERTIES FAIL_REGULAR_EXPRESSION "FAIL")
