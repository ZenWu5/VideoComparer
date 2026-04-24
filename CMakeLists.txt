cmake_minimum_required(VERSION 3.24)

project(VideoComparer VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

option(VIDEOCOMPARER_BUILD_TESTS "Build unit tests" ON)

find_package(Qt6 REQUIRED COMPONENTS Core Widgets OpenGL OpenGLWidgets Test)
find_package(FFMPEG REQUIRED)

if(DEFINED VCPKG_INSTALLED_DIR)
    set(VIDEOCOMPARER_VCPKG_ROOT "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}")
else()
    get_filename_component(VIDEOCOMPARER_QT6_DIR "${Qt6_DIR}" DIRECTORY)
    get_filename_component(VIDEOCOMPARER_QT6_ROOT "${VIDEOCOMPARER_QT6_DIR}" DIRECTORY)
    set(VIDEOCOMPARER_VCPKG_ROOT "${VIDEOCOMPARER_QT6_ROOT}")
endif()

set(VIDEOCOMPARER_QT_TOOL_DIR "${VIDEOCOMPARER_VCPKG_ROOT}/tools/Qt6/bin")
set(VIDEOCOMPARER_QT_PLATFORM_RELEASE_DLL "${VIDEOCOMPARER_VCPKG_ROOT}/Qt6/plugins/platforms/qwindows.dll")
set(VIDEOCOMPARER_QT_PLATFORM_DEBUG_DLL "${VIDEOCOMPARER_VCPKG_ROOT}/debug/Qt6/plugins/platforms/qwindowsd.dll")

add_library(videocomparer_core STATIC
    include/videocomparer/common/Logging.h
    src/common/Logging.cpp
)
target_include_directories(videocomparer_core
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)
target_link_libraries(videocomparer_core
    PUBLIC
        Qt6::Core
)

add_library(videocomparer_decoder STATIC
    include/videocomparer/common/BoundedFrameQueue.h
    include/videocomparer/common/DecoderError.h
    include/videocomparer/common/FfmpegWrappers.h
    include/videocomparer/common/VideoFrame.h
    include/videocomparer/decoder/FrameMath.h
    include/videocomparer/decoder/FrameAccurateDecoder.h
    src/decoder/FrameMath.cpp
    src/decoder/FrameAccurateDecoder.cpp
)
target_include_directories(videocomparer_decoder
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${FFMPEG_INCLUDE_DIRS}
)
target_compile_definitions(videocomparer_decoder
    PUBLIC
        __STDC_CONSTANT_MACROS
        __STDC_FORMAT_MACROS
)
target_link_libraries(videocomparer_decoder
    PUBLIC
        videocomparer_core
        ${FFMPEG_LIBRARIES}
        Qt6::Core
)

add_library(videocomparer_render STATIC
    include/videocomparer/render/VideoGLWidget.h
    src/render/VideoGLWidget.cpp
)
target_include_directories(videocomparer_render
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)
target_compile_definitions(videocomparer_render
    PUBLIC
        VIDEOCOMPARER_SHADER_DIR="${CMAKE_CURRENT_SOURCE_DIR}/assets/shaders"
)
target_link_libraries(videocomparer_render
    PUBLIC
        videocomparer_core
        Qt6::Widgets
        Qt6::OpenGL
        Qt6::OpenGLWidgets
)

add_library(videocomparer_controller STATIC
    include/videocomparer/controller/SyncController.h
    src/controller/SyncController.cpp
)
target_include_directories(videocomparer_controller
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)
target_link_libraries(videocomparer_controller
    PUBLIC
        videocomparer_core
        videocomparer_decoder
        Qt6::Core
)

add_executable(videocomparer_app WIN32
    include/videocomparer/app/MainWindow.h
    src/app/main.cpp
    src/app/MainWindow.cpp
)
target_include_directories(videocomparer_app
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)
target_link_libraries(videocomparer_app
    PRIVATE
        videocomparer_core
        videocomparer_decoder
        videocomparer_render
        videocomparer_controller
        Qt6::Widgets
)

file(GENERATE
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/qt.conf"
    CONTENT "[Paths]\nPlugins = platforms\n"
)

add_custom_command(TARGET videocomparer_app POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:videocomparer_app>/platforms"
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:videocomparer_app>/assets"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "$<$<CONFIG:Debug>:${VIDEOCOMPARER_QT_PLATFORM_DEBUG_DLL}>$<$<NOT:$<CONFIG:Debug>>:${VIDEOCOMPARER_QT_PLATFORM_RELEASE_DLL}>"
        "$<TARGET_FILE_DIR:videocomparer_app>/platforms/"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/assets/shaders"
        "$<TARGET_FILE_DIR:videocomparer_app>/assets/shaders"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_BINARY_DIR}/qt.conf"
        "$<TARGET_FILE_DIR:videocomparer_app>/qt.conf"
)

configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/BundleApp.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/BundleApp.cmake"
    @ONLY
)

add_custom_target(bundle_portable
    COMMAND ${CMAKE_COMMAND}
        -DAPP_DIR="$<TARGET_FILE_DIR:videocomparer_app>"
        -DBUNDLE_DIR="${CMAKE_CURRENT_BINARY_DIR}/portable/$<CONFIG>/VideoComparer"
        -DAPP_NAME="$<TARGET_FILE_NAME:videocomparer_app>"
        -P "${CMAKE_CURRENT_BINARY_DIR}/BundleApp.cmake"
    DEPENDS videocomparer_app
    COMMENT "Create a portable VideoComparer bundle"
)

if(VIDEOCOMPARER_BUILD_TESTS)
    enable_testing()

    add_executable(videocomparer_tests_queue
        tests/test_bounded_frame_queue.cpp
    )
    target_include_directories(videocomparer_tests_queue
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/include
    )
    target_link_libraries(videocomparer_tests_queue
        PRIVATE
            videocomparer_core
    )
    add_test(NAME bounded_frame_queue COMMAND videocomparer_tests_queue)

    add_executable(videocomparer_tests_decoder_math
        tests/test_decoder_math.cpp
    )
    target_include_directories(videocomparer_tests_decoder_math
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/include
    )
    target_link_libraries(videocomparer_tests_decoder_math
        PRIVATE
            videocomparer_decoder
    )
    add_test(NAME decoder_math COMMAND videocomparer_tests_decoder_math)

    add_executable(videocomparer_tests_decoder_open
        tests/test_decoder_open.cpp
    )
    target_include_directories(videocomparer_tests_decoder_open
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/include
    )
    target_link_libraries(videocomparer_tests_decoder_open
        PRIVATE
            videocomparer_decoder
    )
    add_test(NAME decoder_open COMMAND videocomparer_tests_decoder_open)
endif()
