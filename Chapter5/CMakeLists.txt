cmake_minimum_required(VERSION 3.20)
project(Chapter5 LANGUAGES CXX)

set(COMMON_SOURCES
    mcast_socket.cpp
    tcp_server.cpp
    tcp_socket.cpp
)

find_package(Threads REQUIRED)

add_library(libcommon STATIC ${COMMON_SOURCES})
target_compile_features(libcommon PUBLIC cxx_std_23)
target_include_directories(libcommon PUBLIC ${PROJECT_SOURCE_DIR})
target_link_libraries(libcommon PUBLIC Threads::Threads)

add_executable(thread_example thread_example.cpp)
target_link_libraries(thread_example PRIVATE libcommon)

add_executable(mem_pool_example mem_pool_example.cpp)
target_link_libraries(mem_pool_example PRIVATE libcommon)

add_executable(lf_queue_example lf_queue_example.cpp)
target_link_libraries(lf_queue_example PRIVATE libcommon)

add_executable(logging_example logging_example.cpp)
target_link_libraries(logging_example PRIVATE libcommon)

add_executable(socket_example socket_example.cpp)
target_link_libraries(socket_example PRIVATE libcommon)
