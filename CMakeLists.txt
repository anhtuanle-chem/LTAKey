cmake_minimum_required(VERSION 3.20)
project(VietKey LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(MSVC)
  add_compile_options(/utf-8 /W4)
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# Engine của UniKey (GPL/LGPL), xem third_party/ukengine/README.md
set(UK third_party/ukengine)
add_library(ukengine STATIC ${UK}/byteio.cpp ${UK}/charset.cpp ${UK}/convert.cpp ${UK}/data.cpp
            ${UK}/inputproc.cpp ${UK}/mactab.cpp ${UK}/pattern.cpp ${UK}/ukengine.cpp)
target_include_directories(ukengine PUBLIC ${UK})
if(MSVC)
  target_compile_options(ukengine PRIVATE /W1)
  target_compile_definitions(ukengine PRIVATE _CRT_SECURE_NO_WARNINGS _CRT_NONSTDC_NO_WARNINGS)
endif()

add_library(engine STATIC engine/viet_engine.cpp engine/composer.cpp engine/charset_out.cpp)
target_include_directories(engine PUBLIC engine)
target_link_libraries(engine PRIVATE ukengine)

add_executable(engine_tests tests/test_main.cpp app/app_rules.cpp)
target_include_directories(engine_tests PRIVATE app)
target_link_libraries(engine_tests PRIVATE engine)
enable_testing()
add_test(NAME engine COMMAND engine_tests)

if(WIN32)
  add_executable(VietKey WIN32 app/main.cpp app/settings.cpp app/settings_window.cpp
                 app/app_rules.cpp app/ui.cpp app/output.cpp app/tray.cpp app/convert_window.cpp
                 app/VietKey.manifest)
  target_compile_definitions(VietKey PRIVATE UNICODE _UNICODE)
  target_link_libraries(VietKey PRIVATE engine user32 gdi32 shell32 advapi32 comctl32 comdlg32 normaliz)
  add_custom_command(TARGET VietKey POST_BUILD
    COMMAND ${CMAKE_COMMAND} -DSOURCE=${CMAKE_SOURCE_DIR}/macro.txt
            -DDEST=$<TARGET_FILE_DIR:VietKey>/macro.txt
            -P ${CMAKE_SOURCE_DIR}/cmake/seed_macro.cmake)
endif()
