set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(WHISPER_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(WHISPER_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(WHISPER_BUILD_SERVER OFF CACHE BOOL "" FORCE)
set(WHISPER_ALL_WARNINGS OFF CACHE BOOL "" FORCE)

add_subdirectory(third_party/whisper.cpp EXCLUDE_FROM_ALL)

add_library(speechnotes_core STATIC
    src/audio_pipeline.cpp
    src/resampler.cpp
    src/vad.cpp
    src/whisper_engine.cpp
    src/transcript_assembler.cpp
    src/transcriber.cpp
)

target_compile_features(speechnotes_core PUBLIC cxx_std_17)
target_include_directories(speechnotes_core
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
    PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
        "${CMAKE_CURRENT_SOURCE_DIR}/third_party/whisper.cpp/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/third_party/whisper.cpp/ggml/include"
)
target_link_libraries(speechnotes_core PRIVATE whisper)
set_target_properties(speechnotes_core PROPERTIES POSITION_INDEPENDENT_CODE ON)

add_library(speechnotes_bridge SHARED
    src/speechnotes_bridge.cpp
)

target_compile_features(speechnotes_bridge PUBLIC cxx_std_17)
target_include_directories(speechnotes_bridge
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
    PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
)
target_link_libraries(speechnotes_bridge PRIVATE speechnotes_core)
set_target_properties(speechnotes_bridge PROPERTIES
    OUTPUT_NAME "speechnotes_bridge"
    BUILD_WITH_INSTALL_NAME_DIR YES
    INSTALL_NAME_DIR "@rpath"
)
