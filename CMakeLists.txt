cmake_minimum_required(VERSION 3.20)
project(LTAKey VERSION 1.7.5 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(MSVC)
  # /Brepro: cùng mã nguồn thì ra cùng file, để LTAKey so được IME đang cài với bản đi kèm
  add_compile_options(/utf-8 /W4 /Brepro)
  add_link_options(/Brepro)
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

add_library(engine STATIC engine/viet_engine.cpp engine/composer.cpp engine/charset_out.cpp
            engine/inline_text.cpp engine/spelling.cpp engine/json.cpp engine/ai_spelling.cpp engine/live_check.cpp)
target_include_directories(engine PUBLIC engine)
target_link_libraries(engine PRIVATE ukengine)

add_executable(engine_tests tests/test_main.cpp app/app_rules.cpp)
target_include_directories(engine_tests PRIVATE app)
target_link_libraries(engine_tests PRIVATE engine)
target_compile_definitions(engine_tests PRIVATE DICTIONARY="${CMAKE_SOURCE_DIR}/third_party/wordlist/Viet74K.txt")
enable_testing()
add_test(NAME engine COMMAND engine_tests)

if(WIN32)
  # DLL IME. Ứng dụng 32-bit cần bản 32-bit, xem build.ps1
  if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    set(VK_BITS 64)
  else()
    set(VK_BITS 32)
  endif()
  add_library(LTAKeyIme SHARED ime/text_service.cpp ime/LTAKeyIme.def ime/LTAKeyIme.rc)
  set_source_files_properties(ime/LTAKeyIme.rc PROPERTIES
    COMPILE_FLAGS "/dLTAKEY_VERSION_COMMAS=${PROJECT_VERSION_MAJOR},${PROJECT_VERSION_MINOR},${PROJECT_VERSION_PATCH},0"
    COMPILE_DEFINITIONS "LTAKEY_VERSION=\"${PROJECT_VERSION}\"")
  set_target_properties(LTAKeyIme PROPERTIES OUTPUT_NAME LTAKeyIme${VK_BITS})
  target_compile_definitions(LTAKeyIme PRIVATE UNICODE _UNICODE)
  target_link_libraries(LTAKeyIme PRIVATE engine user32 advapi32 ole32 oleaut32 uuid)
  add_executable(ime_tests tests/ime_test.cpp)
  target_include_directories(ime_tests PRIVATE ime)
  target_compile_definitions(ime_tests PRIVATE UNICODE _UNICODE)
  target_link_libraries(ime_tests PRIVATE user32 advapi32 ole32 uuid)

  add_executable(LTAKey WIN32 app/main.cpp app/settings.cpp app/settings_window.cpp
                 app/app_rules.cpp app/theme.cpp app/ui.cpp app/hotkey.cpp app/macro_window.cpp app/output.cpp app/tray.cpp app/tray_menu.cpp app/convert_window.cpp app/ime_control.cpp
                 app/apps_window.cpp app/spell_window.cpp app/update_check.cpp app/http.cpp
                 app/ai_check.cpp app/guide_window.cpp app/caret.cpp app/store_package.cpp
                 app/LTAKey.manifest app/LTAKey.rc)
  set_source_files_properties(app/settings_window.cpp app/main.cpp app/update_check.cpp PROPERTIES
    COMPILE_DEFINITIONS "LTAKEY_VERSION=\"${PROJECT_VERSION}\"")
  set_source_files_properties(app/store_package.cpp PROPERTIES COMPILE_OPTIONS "/std:c++20;/EHsc")   # C++/WinRT
  set_source_files_properties(app/LTAKey.rc PROPERTIES
    COMPILE_FLAGS "/dLTAKEY_VERSION_COMMAS=${PROJECT_VERSION_MAJOR},${PROJECT_VERSION_MINOR},${PROJECT_VERSION_PATCH},0"
    COMPILE_DEFINITIONS "LTAKEY_VERSION=\"${PROJECT_VERSION}\""
    OBJECT_DEPENDS ${CMAKE_SOURCE_DIR}/app/LTAKey.ico)
  target_compile_definitions(LTAKey PRIVATE UNICODE _UNICODE)
  target_link_libraries(LTAKey PRIVATE engine user32 gdi32 shell32 advapi32 comctl32 comdlg32 uxtheme dwmapi gdiplus normaliz ole32 oleaut32 oleacc uuid winhttp crypt32 wintrust bcrypt windowsapp)
  add_custom_command(TARGET LTAKey POST_BUILD
    COMMAND ${CMAKE_COMMAND} -DSOURCE=${CMAKE_SOURCE_DIR}/macro.txt
            -DDEST=$<TARGET_FILE_DIR:LTAKey>/macro.txt
            -P ${CMAKE_SOURCE_DIR}/cmake/seed_macro.cmake
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_SOURCE_DIR}/third_party/wordlist/Viet74K.txt
            $<TARGET_FILE_DIR:LTAKey>/tudien.txt)
endif()
