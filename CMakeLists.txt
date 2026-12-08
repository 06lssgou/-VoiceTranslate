cmake_minimum_required(VERSION 3.20)

project(VoiceTranslate LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

find_package(Qt6 REQUIRED COMPONENTS Widgets Network Concurrent Sql)

# ---- whisper.cpp (static) ----
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(WHISPER_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(WHISPER_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(WHISPER_BUILD_SERVER OFF CACHE BOOL "" FORCE)
set(WHISPER_ALL_WARNINGS OFF CACHE BOOL "" FORCE)
add_subdirectory(third_party/whisper.cpp)

add_executable(VoiceTranslate WIN32
    src/main.cpp
    src/MainWindow.cpp
    src/MainWindow.h
    src/Translator.cpp
    src/Translator.h
    src/Dictionary.cpp
    src/Dictionary.h
    src/StudyStore.cpp
    src/StudyStore.h
    src/StudyPage.cpp
    src/StudyPage.h
    src/QuizPage.cpp
    src/QuizPage.h
    src/SentencePage.cpp
    src/SentencePage.h
    src/Hotkeys.cpp
    src/Hotkeys.h
    src/HotkeysDialog.cpp
    src/HotkeysDialog.h
    src/ListenPage.cpp
    src/ListenPage.h
    src/EstimatePage.cpp
    src/EstimatePage.h
    src/TakeWord.cpp
    src/TakeWord.h
    src/AudioRecorder.cpp
    src/AudioRecorder.h
    src/SpeechRecognizer.cpp
    src/SpeechRecognizer.h
    src/Speaker.cpp
    src/Speaker.h
    src/SoundFeedback.cpp
    src/SoundFeedback.h
)

target_link_libraries(VoiceTranslate PRIVATE
    Qt6::Widgets
    Qt6::Network
    Qt6::Concurrent
    Qt6::Sql
    whisper
    winmm
    ole32
    sapi
    user32
)

if(MINGW)
    target_compile_options(VoiceTranslate PRIVATE
        -finput-charset=UTF-8 -fexec-charset=UTF-8)
endif()

if(MSVC)
    target_compile_options(VoiceTranslate PRIVATE /utf-8)
endif()

# ---- developer self-test (console, not installed) ----
add_executable(study_selftest
    tools/study_selftest.cpp
    src/StudyStore.cpp
    src/StudyStore.h
)
target_link_libraries(study_selftest PRIVATE Qt6::Core Qt6::Sql)
target_include_directories(study_selftest PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_compile_definitions(study_selftest PRIVATE
    DICT_PATH="${CMAKE_SOURCE_DIR}/data/ecdict.db"
    EXAMPLES_PATH="${CMAKE_SOURCE_DIR}/data/examples.tsv"
)
if(MSVC)
    target_compile_options(study_selftest PRIVATE /utf-8)
endif()

# copy model and dictionary data next to the executable at build time
# models/ 里只有下载来的大模型、且被 .gitignore 排除，干净克隆里可能没有该目录，
# 不存在就跳过拷贝（仅语音功能不可用），不要让 POST_BUILD 失败把整个构建打断。
if(EXISTS "${CMAKE_SOURCE_DIR}/models")
    add_custom_command(TARGET VoiceTranslate POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_SOURCE_DIR}/models" "$<TARGET_FILE_DIR:VoiceTranslate>/models"
    )
endif()
add_custom_command(TARGET VoiceTranslate POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_SOURCE_DIR}/data" "$<TARGET_FILE_DIR:VoiceTranslate>/data"
)
