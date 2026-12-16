cmake_minimum_required(VERSION 3.22)
project(MaXXXtudio VERSION 0.2.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

include(FetchContent)

# ---- Core: modelo musical puro, SEM JUCE (testavel e reutilizavel) ----
add_subdirectory(core)

# ---- Testes do core ----
option(ROLL_BUILD_TESTS "Build core unit tests" ON)
if(ROLL_BUILD_TESTS)
    FetchContent_Declare(Catch2
        GIT_REPOSITORY https://github.com/catchorg/Catch2.git
        GIT_TAG v3.16.1)
    FetchContent_MakeAvailable(Catch2)
    enable_testing()
    add_subdirectory(tests)
endif()

# ---- App (JUCE) ----
option(ROLL_BUILD_APP "Build the JUCE application" ON)
if(ROLL_BUILD_APP)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.15)
    FetchContent_MakeAvailable(JUCE)

    FetchContent_Declare(shine
        GIT_REPOSITORY https://github.com/savonet/shine.git
        GIT_TAG 4.0.0)
    FetchContent_MakeAvailable(shine)

    add_library(shine STATIC
        "${shine_SOURCE_DIR}/src/lib/bitstream.c"
        "${shine_SOURCE_DIR}/src/lib/huffman.c"
        "${shine_SOURCE_DIR}/src/lib/kernels.c"
        "${shine_SOURCE_DIR}/src/lib/kernels_arm.c"
        "${shine_SOURCE_DIR}/src/lib/kernels_x86.c"
        "${shine_SOURCE_DIR}/src/lib/l3bitstream.c"
        "${shine_SOURCE_DIR}/src/lib/l3loop.c"
        "${shine_SOURCE_DIR}/src/lib/l3mdct.c"
        "${shine_SOURCE_DIR}/src/lib/info.c"
        "${shine_SOURCE_DIR}/src/lib/l3subband.c"
        "${shine_SOURCE_DIR}/src/lib/layer3.c"
        "${shine_SOURCE_DIR}/src/lib/resample.c"
        "${shine_SOURCE_DIR}/src/lib/reservoir.c"
        "${shine_SOURCE_DIR}/src/lib/tables.c"
        "${shine_SOURCE_DIR}/src/lib/precomputed_tables.c"
        "${shine_SOURCE_DIR}/src/lib/psy.c")
    target_include_directories(shine PUBLIC "${shine_SOURCE_DIR}/src/lib")
    if(MSVC)
        target_compile_options(shine PRIVATE /w)
    else()
        target_compile_options(shine PRIVATE -w)
    endif()

    add_subdirectory(app)
    add_subdirectory(tools/AssetPrep "${CMAKE_CURRENT_BINARY_DIR}/tools/AssetPrep")
endif()
