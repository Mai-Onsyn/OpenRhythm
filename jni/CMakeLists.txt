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

set(GENERATED_JNI_DIR "${CMAKE_CURRENT_SOURCE_DIR}/src/include")

if(ANDROID)
    target_include_directories(${PROJECT_NAME} PRIVATE
            "${GENERATED_JNI_DIR}"
    )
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