
cmake_minimum_required(VERSION 3.16)

project(YouKeep
    VERSION 1.0.0
    DESCRIPTION "YouKeep - YouTube MP4 Downloader"
    LANGUAGES CXX RC
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Threads REQUIRED)

add_executable(YouKeep WIN32
    src/main.cpp
    resources/app.rc
)

target_include_directories(YouKeep PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_compile_definitions(YouKeep PRIVATE
    UNICODE
    _UNICODE
    WINVER=0x0601
    _WIN32_WINNT=0x0601
    NTDDI_VERSION=0x06010000
)

target_link_libraries(YouKeep PRIVATE
    comctl32
    shell32
    ole32
    Threads::Threads
)

if(MINGW)
    target_link_options(YouKeep PRIVATE -municode)

    if(CMAKE_CXX_COMPILER_VERSION VERSION_LESS 9)
        target_link_libraries(YouKeep PRIVATE stdc++fs)
    endif()
endif()

if(MSVC)
    target_compile_options(YouKeep PRIVATE
        /W4
        /permissive-
    )
endif()

set_target_properties(YouKeep PROPERTIES
    OUTPUT_NAME "YouKeep"
)

install(TARGETS YouKeep
    RUNTIME DESTINATION .
)

message(STATUS "================================")
message(STATUS "Configuring YouKeep")
message(STATUS "Version: 1.0.0")
message(STATUS "Target: Windows 7+")
message(STATUS "Architecture: ${CMAKE_SIZEOF_VOID_P}")
message(STATUS "================================")
