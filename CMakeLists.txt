cmake_minimum_required(VERSION 3.28)

project(SpeechNotes LANGUAGES C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_subdirectory(core)

find_program(SWIFTC_EXECUTABLE swiftc REQUIRED)

file(GLOB_RECURSE SPEECHNOTES_SWIFT_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_SOURCE_DIR}/apps/macos/Sources/*.swift"
)

set(SPEECHNOTES_BRIDGING_HEADER "${CMAKE_SOURCE_DIR}/apps/macos/Sources/Bridge/SpeechNotes-Bridging-Header.h")
set(SPEECHNOTES_INFO_PLIST "${CMAKE_SOURCE_DIR}/apps/macos/Resources/Info.plist")
set(SPEECHNOTES_ENTITLEMENTS "${CMAKE_SOURCE_DIR}/apps/macos/project.entitlements")
set(SPEECHNOTES_APP_BUNDLE "${CMAKE_BINARY_DIR}/apps/SpeechNotes.app")
set(SPEECHNOTES_APP_BINARY "${SPEECHNOTES_APP_BUNDLE}/Contents/MacOS/SpeechNotes")

add_custom_command(
    OUTPUT "${SPEECHNOTES_APP_BINARY}"
    COMMAND "${CMAKE_SOURCE_DIR}/scripts/build_macos_app.sh"
            "${CMAKE_SOURCE_DIR}"
            "${CMAKE_BINARY_DIR}"
            "$<TARGET_FILE:speechnotes_bridge>"
    DEPENDS
        speechnotes_bridge
        ${SPEECHNOTES_SWIFT_SOURCES}
        "${SPEECHNOTES_BRIDGING_HEADER}"
        "${SPEECHNOTES_INFO_PLIST}"
        "${SPEECHNOTES_ENTITLEMENTS}"
        "${CMAKE_SOURCE_DIR}/scripts/build_macos_app.sh"
    VERBATIM
)

add_custom_target(speechnotes_macos_app ALL
    DEPENDS "${SPEECHNOTES_APP_BINARY}"
)
