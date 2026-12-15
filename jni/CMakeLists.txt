cmake_minimum_required(VERSION 4.0)
project(open_rhythm_jni)

set(CMAKE_CXX_STANDARD 23)

file(GLOB_RECURSE SOURCES "src/*.cpp" "src/*.h")
file(GLOB_RECURSE MODULES "src/*.ixx")

add_library(${PROJECT_NAME} SHARED ${SOURCES})

target_sources(${PROJECT_NAME} PUBLIC
        FILE_SET CXX_MODULES
        BASE_DIRS src
        FILES ${MODULES}
)

target_include_directories(${PROJECT_NAME} PRIVATE "src/include")

if (MSVC)
    add_compile_options(/utf-8)
endif ()

# 安卓体积优化
if (ANDROID)
    target_compile_options(${PROJECT_NAME} PRIVATE -g0)

    target_link_options(${PROJECT_NAME} PRIVATE
            "LINKER:--exclude-libs,ALL"
            "LINKER:--icf=all"
    )
    target_link_libraries(${PROJECT_NAME} PRIVATE log)
endif ()

set(GENERATED_JNI_DIR "${CMAKE_CURRENT_SOURCE_DIR}/src/include")

# JNI 头文件
if(ANDROID)
    target_include_directories(${PROJECT_NAME} PRIVATE "${GENERATED_JNI_DIR}")
else()
    find_package(JNI QUIET)
    if (JNI_INCLUDE_DIRS)
        target_include_directories(${PROJECT_NAME} PRIVATE ${JNI_INCLUDE_DIRS})
        message(STATUS "JNI headers = ${JNI_INCLUDE_DIRS}")
    else()
        if (NOT JAVA_HOME)
            set(JAVA_HOME "$ENV{JAVA_HOME}")
        endif()
        if (JAVA_HOME)
            target_include_directories(${PROJECT_NAME} PRIVATE "${JAVA_HOME}/include")
            if (WIN32)
                target_include_directories(${PROJECT_NAME} PRIVATE "${JAVA_HOME}/include/win32")
            elseif (APPLE)
                target_include_directories(${PROJECT_NAME} PRIVATE "${JAVA_HOME}/include/darwin")
            else()
                target_include_directories(${PROJECT_NAME} PRIVATE "${JAVA_HOME}/include/linux")
            endif()
            message(STATUS "JNI headers = ${JAVA_HOME}/include (from JAVA_HOME)")
        else()
            message(FATAL_ERROR "Cannot find JNI headers. Please set JAVA_HOME")
        endif()
    endif()
endif()

# 库输出
if(ANDROID)
    set(PLATFORM "android")
elseif(WIN32)
    set(PLATFORM "windows")
elseif(APPLE)
    set(PLATFORM "macos")
elseif(UNIX)
    set(PLATFORM "linux")
else()
    message(FATAL_ERROR "Unsupported platform")
endif()

if(ANDROID)
    set(ARCH "${ANDROID_ABI}")
elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64|amd64)$")
    set(ARCH "x64")
elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm64|ARM64)$")
    set(ARCH "arm64")
elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "^(i386|i686|x86)$")
    set(ARCH "x86")
elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "^(armv7|armv7l)$")
    set(ARCH "arm")
else()
    message(FATAL_ERROR "Unknown architecture: ${CMAKE_SYSTEM_PROCESSOR}")
endif()

if(ANDROID)
    set(PLATFORM_DIR "${CMAKE_SOURCE_DIR}/binaries/android/${ANDROID_ABI}")
else()
    set(PLATFORM_DIR "${CMAKE_SOURCE_DIR}/binaries/${PLATFORM}-${ARCH}")
endif()

message(STATUS "Compiler Target: ${PLATFORM_DIR}")

set_target_properties(${PROJECT_NAME} PROPERTIES
        LIBRARY_OUTPUT_DIRECTORY ${PLATFORM_DIR}
        RUNTIME_OUTPUT_DIRECTORY ${PLATFORM_DIR}
)

if (WIN32)
    target_link_libraries(${PROJECT_NAME} PRIVATE "${PLATFORM_DIR}/xsynth.dll.lib")
else()
    target_link_libraries(${PROJECT_NAME} PRIVATE
            "-L${PLATFORM_DIR}"
            "-lxsynth"
    )
endif ()