cmake_minimum_required(VERSION 3.16)
project(LamerVault VERSION 1.0.0 LANGUAGES CXX)

add_executable(lamervault lamervault.cpp)
target_compile_features(lamervault PRIVATE cxx_std_20)
target_compile_options(lamervault PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow)

install(TARGETS lamervault RUNTIME DESTINATION bin)
