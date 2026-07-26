cmake_minimum_required(VERSION 3.16)
project(cover_allocate_select LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

find_program(CLANG_BIN NAMES clang REQUIRED)
find_program(OPT_BIN NAMES opt REQUIRED)
find_program(LLVM_CONFIG_BIN NAMES llvm-config REQUIRED)

execute_process(
    COMMAND ${LLVM_CONFIG_BIN} --version
    OUTPUT_VARIABLE LLVM_VERSION_STR
    OUTPUT_STRIP_TRAILING_WHITESPACE
)
string(REGEX MATCH "^[0-9]+" LLVM_VERSION_MAJOR_STR "${LLVM_VERSION_STR}")
if(LLVM_VERSION_MAJOR_STR LESS 18)
    message(FATAL_ERROR "LLVM >= 18 is required, found ${LLVM_VERSION_STR}")
endif()

execute_process(
    COMMAND ${LLVM_CONFIG_BIN} --cxxflags
    OUTPUT_VARIABLE LLVM_CXXFLAGS_RAW
    OUTPUT_STRIP_TRAILING_WHITESPACE
)
separate_arguments(LLVM_CXXFLAGS NATIVE_COMMAND "${LLVM_CXXFLAGS_RAW}")

execute_process(
    COMMAND ${LLVM_CONFIG_BIN} --ldflags
    OUTPUT_VARIABLE LLVM_LDFLAGS_RAW
    OUTPUT_STRIP_TRAILING_WHITESPACE
)
separate_arguments(LLVM_LDFLAGS NATIVE_COMMAND "${LLVM_LDFLAGS_RAW}")

execute_process(
    COMMAND ${LLVM_CONFIG_BIN} --libs core analysis support transformutils scalaropts passes
    OUTPUT_VARIABLE LLVM_LIBS_RAW
    OUTPUT_STRIP_TRAILING_WHITESPACE
)
separate_arguments(LLVM_LIBS NATIVE_COMMAND "${LLVM_LIBS_RAW}")

execute_process(
    COMMAND ${LLVM_CONFIG_BIN} --system-libs
    OUTPUT_VARIABLE LLVM_SYSTEM_LIBS_RAW
    OUTPUT_STRIP_TRAILING_WHITESPACE
)
separate_arguments(LLVM_SYSTEM_LIBS NATIVE_COMMAND "${LLVM_SYSTEM_LIBS_RAW}")

file(STRINGS "${CMAKE_SOURCE_DIR}/target_input.txt" TARGET_INPUT_LINES)
list(LENGTH TARGET_INPUT_LINES TARGET_INPUT_LEN)
if(TARGET_INPUT_LEN LESS 2)
    message(FATAL_ERROR "target_input.txt must provide absolute source path in line1 and function name in line2")
endif()

list(GET TARGET_INPUT_LINES 0 TARGET_SOURCE_PATH)
list(GET TARGET_INPUT_LINES 1 TARGET_FUNCTION_NAME)
string(STRIP "${TARGET_SOURCE_PATH}" TARGET_SOURCE_PATH)
string(STRIP "${TARGET_FUNCTION_NAME}" TARGET_FUNCTION_NAME)

if(NOT EXISTS "${TARGET_SOURCE_PATH}")
    message(FATAL_ERROR "Target source does not exist: ${TARGET_SOURCE_PATH}")
endif()

set(INSTRUMENTATION_OUTPUT_DIR "${CMAKE_SOURCE_DIR}/output")
set(INSTRUMENTATION_RESULT_PATH "${INSTRUMENTATION_OUTPUT_DIR}/instrumentation_result.txt")
set(TARGET_BC "${CMAKE_BINARY_DIR}/target.bc")
set(TARGET_INSTRUMENTED_BC "${CMAKE_BINARY_DIR}/target.instrumented.bc")
set(TARGET_INSTRUMENTED_OBJ "${CMAKE_BINARY_DIR}/target.instrumented.o")

add_library(insert_cover MODULE
    src/instrumentation/insert_module/insert_cover_pass.cpp
    src/instrumentation/insert_module/front_eval_purity.cpp
    src/instrumentation/insert_module/front_eval_emit.cpp
)
target_include_directories(insert_cover PRIVATE include)
target_compile_options(insert_cover PRIVATE ${LLVM_CXXFLAGS})
target_link_options(insert_cover PRIVATE ${LLVM_LDFLAGS})
target_link_libraries(insert_cover PRIVATE ${LLVM_LIBS} ${LLVM_SYSTEM_LIBS})
set_target_properties(insert_cover PROPERTIES
    PREFIX ""
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib"
    OUTPUT_NAME "insert_cover"
)

if(DEFINED ENV{FE_VERIFY})
    set(FE_VERIFY_ENV "FE_VERIFY=1")
else()
    set(FE_VERIFY_ENV "")
endif()

add_custom_command(
    OUTPUT "${TARGET_INSTRUMENTED_OBJ}" "${INSTRUMENTATION_RESULT_PATH}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${INSTRUMENTATION_OUTPUT_DIR}"
    COMMAND ${CLANG_BIN} -g -fno-math-errno -fno-trapping-math -emit-llvm -c -fPIC -Xclang -disable-O0-optnone
            "${TARGET_SOURCE_PATH}" -o "${TARGET_BC}"
    COMMAND ${CMAKE_COMMAND} -E env ${FE_VERIFY_ENV} ${OPT_BIN}
            -load-pass-plugin "$<TARGET_FILE:insert_cover>"
            "-passes=function(mem2reg),insert-cover"
            -funcname=${TARGET_FUNCTION_NAME}
            "${TARGET_BC}"
            -o "${TARGET_INSTRUMENTED_BC}"
    COMMAND ${CLANG_BIN} -fPIC -c "${TARGET_INSTRUMENTED_BC}" -o "${TARGET_INSTRUMENTED_OBJ}"
    DEPENDS insert_cover "${TARGET_SOURCE_PATH}"
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
    COMMENT "Instrumenting target source and generating object"
    VERBATIM
)
add_custom_target(instrument_target ALL DEPENDS "${TARGET_INSTRUMENTED_OBJ}" "${INSTRUMENTATION_RESULT_PATH}")

file(GLOB_RECURSE PROJECT_SOURCES CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/src/*.cpp")
list(REMOVE_ITEM PROJECT_SOURCES "${CMAKE_SOURCE_DIR}/src/instrumentation/insert_module/insert_cover_pass.cpp")
list(REMOVE_ITEM PROJECT_SOURCES "${CMAKE_SOURCE_DIR}/src/instrumentation/insert_module/front_eval_purity.cpp")
list(REMOVE_ITEM PROJECT_SOURCES "${CMAKE_SOURCE_DIR}/src/instrumentation/insert_module/front_eval_emit.cpp")
list(REMOVE_ITEM PROJECT_SOURCES "${CMAKE_SOURCE_DIR}/src/instrumentation/insert_module/front_eval_verify.cpp")

add_executable(cover_allocate_select
    ${PROJECT_SOURCES}
    "${TARGET_INSTRUMENTED_OBJ}"
)
target_include_directories(cover_allocate_select PRIVATE include)
add_dependencies(cover_allocate_select instrument_target)
set_target_properties(cover_allocate_select PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)

if(DEFINED ENV{FE_VERIFY})
    file(GLOB_RECURSE VERIFY_SOURCES CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/src/*.cpp")
    list(REMOVE_ITEM VERIFY_SOURCES "${CMAKE_SOURCE_DIR}/src/instrumentation/insert_module/insert_cover_pass.cpp")
    list(REMOVE_ITEM VERIFY_SOURCES "${CMAKE_SOURCE_DIR}/src/instrumentation/insert_module/front_eval_purity.cpp")
    list(REMOVE_ITEM VERIFY_SOURCES "${CMAKE_SOURCE_DIR}/src/instrumentation/insert_module/front_eval_emit.cpp")
    list(REMOVE_ITEM VERIFY_SOURCES "${CMAKE_SOURCE_DIR}/src/instrumentation/insert_module/front_eval_verify.cpp")
    list(REMOVE_ITEM VERIFY_SOURCES "${CMAKE_SOURCE_DIR}/src/main.cpp")

    add_executable(front_eval_verify
        src/instrumentation/insert_module/front_eval_verify.cpp
        ${VERIFY_SOURCES}
        "${TARGET_INSTRUMENTED_OBJ}"
    )
    target_include_directories(front_eval_verify PRIVATE include)
    add_dependencies(front_eval_verify instrument_target)
    set_target_properties(front_eval_verify PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    )
endif()
