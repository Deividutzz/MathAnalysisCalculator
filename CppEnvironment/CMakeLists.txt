cmake_minimum_required(VERSION 3.25)
project(CppEnvironment LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Target 1: Analysis Engine
add_executable(AnalyzisEngine derivativesEngine/ComputeFunction.cpp
        derivativesEngine/DifferentiationEngine.h)

# Native API consumed by the .NET frontend.
add_library(MathEngineNative SHARED derivativesEngine/NativeApi.cpp)
target_compile_definitions(MathEngineNative PRIVATE MATH_ENGINE_NATIVE_EXPORTS)
target_include_directories(MathEngineNative PUBLIC derivativesEngine)
if(MINGW)
    target_link_options(MathEngineNative PRIVATE -static-libgcc -static-libstdc++)
    get_filename_component(MINGW_RUNTIME_DIRECTORY "${CMAKE_CXX_COMPILER}" DIRECTORY)
    find_file(MINGW_WINPTHREAD_RUNTIME
            NAMES libwinpthread-1.dll
            PATHS "${MINGW_RUNTIME_DIRECTORY}"
            NO_DEFAULT_PATH)
    if(MINGW_WINPTHREAD_RUNTIME)
        add_custom_command(TARGET MathEngineNative POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${MINGW_WINPTHREAD_RUNTIME}" "$<TARGET_FILE_DIR:MathEngineNative>")
    endif()
endif()

set(MATH_ENGINE_NATIVE_OUTPUT_DIR "${CMAKE_BINARY_DIR}/native")
set_target_properties(MathEngineNative PROPERTIES
        PREFIX ""
        RUNTIME_OUTPUT_DIRECTORY "${MATH_ENGINE_NATIVE_OUTPUT_DIR}"
        LIBRARY_OUTPUT_DIRECTORY "${MATH_ENGINE_NATIVE_OUTPUT_DIR}")
foreach(configuration DEBUG RELEASE RELWITHDEBINFO MINSIZEREL)
    string(TOUPPER "${configuration}" configuration_upper)
    set_target_properties(MathEngineNative PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY_${configuration_upper} "${MATH_ENGINE_NATIVE_OUTPUT_DIR}"
            LIBRARY_OUTPUT_DIRECTORY_${configuration_upper} "${MATH_ENGINE_NATIVE_OUTPUT_DIR}")
endforeach()

# Target 2: Matrix Determinant Calculator
add_executable(MatrixDetCalc resources/MatrixDetCalc.cpp)

if(MINGW)
    foreach(target AnalyzisEngine MatrixDetCalc)
        target_link_options(${target} PRIVATE -static-libgcc -static-libstdc++)
        if(MINGW_WINPTHREAD_RUNTIME)
            add_custom_command(TARGET ${target} POST_BUILD
                    COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "${MINGW_WINPTHREAD_RUNTIME}" "$<TARGET_FILE_DIR:${target}>")
        endif()
    endforeach()
endif()

include(CTest)
if(BUILD_TESTING)
    add_executable(NativeApiTests tests/NativeApiTests.cpp)
    target_link_libraries(NativeApiTests PRIVATE MathEngineNative)
    if(MINGW)
        target_link_options(NativeApiTests PRIVATE -static-libgcc -static-libstdc++)
    endif()
    set_target_properties(NativeApiTests PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY "${MATH_ENGINE_NATIVE_OUTPUT_DIR}")
    foreach(configuration DEBUG RELEASE RELWITHDEBINFO MINSIZEREL)
        string(TOUPPER "${configuration}" configuration_upper)
        set_target_properties(NativeApiTests PROPERTIES
                RUNTIME_OUTPUT_DIRECTORY_${configuration_upper} "${MATH_ENGINE_NATIVE_OUTPUT_DIR}")
    endforeach()
    add_test(NAME NativeApiTests COMMAND NativeApiTests)
endif()
