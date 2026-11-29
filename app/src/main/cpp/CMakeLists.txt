cmake_minimum_required(VERSION 3.22.1)
project(aoe_native LANGUAGES CXX)

add_library(aoe-native SHARED native-lib.cpp)

target_compile_features(aoe-native PRIVATE cxx_std_17)
