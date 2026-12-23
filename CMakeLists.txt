cmake_minimum_required(VERSION 3.16)
project(Sahran VERSION 1.2.3 LANGUAGES C CXX RC)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

option(DEMO_LAPTOP "Show the laptop-only rows on any machine (for screenshots)" OFF)

add_executable(Sahran WIN32 src/main.cpp res/app.rc)
target_compile_definitions(Sahran PRIVATE UNICODE _UNICODE)
if(DEMO_LAPTOP)
  target_compile_definitions(Sahran PRIVATE DEMO_LAPTOP)
endif()
target_compile_options(Sahran PRIVATE -Wall -Wextra -Wno-missing-field-initializers)
target_link_options(Sahran PRIVATE -municode -static -s)
target_link_libraries(Sahran PRIVATE shell32 ole32 gdi32 advapi32)

# These system DLLs are loaded on first use instead of at startup, so main() can first tell Windows to take them from
# System32 only. Otherwise a fake copy sitting next to Sahran.exe would be loaded in their place.
# If you call a new function from one of them, add its name to the matching file in res/delay.
find_program(DLLTOOL NAMES x86_64-w64-mingw32-dlltool dlltool REQUIRED)
foreach(dll gdiplus dwmapi powrprof usp10 version)
  set(def ${CMAKE_SOURCE_DIR}/res/delay/${dll}.def)
  set(lib ${CMAKE_BINARY_DIR}/lib${dll}_delay.a)
  add_custom_command(OUTPUT ${lib} COMMAND ${DLLTOOL} -m i386:x86-64 -d ${def} -D ${dll}.dll -y ${lib} DEPENDS ${def})
  add_custom_target(${dll}_delay DEPENDS ${lib})
  add_dependencies(Sahran ${dll}_delay)
  target_link_libraries(Sahran PRIVATE ${lib})
endforeach()
target_link_libraries(Sahran PRIVATE delayimp)

foreach(t lid_test lid_real watch_test guard)
  add_executable(${t} tests/${t}.cpp)
  target_link_options(${t} PRIVATE -static)
  target_link_libraries(${t} PRIVATE powrprof advapi32)
endforeach()

# Security test: a stand-in DLL that leaves a file behind if anything loads it
add_library(fake SHARED tests/fake_dll.c)
set_target_properties(fake PROPERTIES PREFIX "")
target_link_options(fake PRIVATE -static)
