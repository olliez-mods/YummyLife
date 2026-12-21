# Voice chat libraries, fetched by yummyLifeBuildScripts/setup-libs.sh and used
# by the client only: call yummylife_voice(<target>)

set(MINIAUDIO_DIR "${CMAKE_SOURCE_DIR}/miniaudio")
set(OPUS_DIR "${CMAKE_SOURCE_DIR}/opus-1.6.1")

if(NOT EXISTS "${MINIAUDIO_DIR}/miniaudio.h" OR NOT EXISTS "${OPUS_DIR}/CMakeLists.txt")
    message(FATAL_ERROR "miniaudio/opus not found - run yummyLifeBuildScripts/setup-libs.sh")
endif()

set(OPUS_INSTALL_PKG_CONFIG_MODULE OFF CACHE BOOL "" FORCE)
set(OPUS_INSTALL_CMAKE_CONFIG_MODULE OFF CACHE BOOL "" FORCE)
if(MINGW)
    # both need libssp, which would be another DLL to ship
    set(OPUS_STACK_PROTECTOR OFF CACHE BOOL "" FORCE)
    set(OPUS_FORTIFY_SOURCE OFF CACHE BOOL "" FORCE)
endif()
add_subdirectory("${OPUS_DIR}" "${CMAKE_BINARY_DIR}/opus" EXCLUDE_FROM_ALL)
target_compile_options(opus PRIVATE -O2)

add_library(yum_miniaudio STATIC EXCLUDE_FROM_ALL gameSource/miniaudioImpl.c)
target_compile_options(yum_miniaudio PRIVATE -O2)
target_include_directories(yum_miniaudio PUBLIC "${MINIAUDIO_DIR}")
target_compile_definitions(yum_miniaudio PUBLIC
    MA_NO_DECODING MA_NO_ENCODING MA_NO_GENERATION
    MA_NO_ENGINE MA_NO_NODE_GRAPH MA_NO_RESOURCE_MANAGER)

if(APPLE)
    # linking the frameworks directly keeps a notarized build possible
    target_compile_definitions(yum_miniaudio PUBLIC MA_NO_RUNTIME_LINKING)
    target_link_libraries(yum_miniaudio "-framework CoreFoundation" "-framework CoreAudio"
        "-framework AudioToolbox")
    if(IOS)
        # on iOS miniaudio uses AVAudioSession, so it is built as Objective-C
        set_source_files_properties(gameSource/miniaudioImpl.c PROPERTIES COMPILE_FLAGS "-x objective-c")
        target_link_libraries(yum_miniaudio "-framework AVFoundation")
    endif()
elseif(NOT WIN32)
    find_package(Threads REQUIRED)
    target_link_libraries(yum_miniaudio Threads::Threads ${CMAKE_DL_LIBS} m)
endif()

function(yummylife_voice target)
    target_link_libraries(${target} yum_miniaudio opus)
endfunction()
