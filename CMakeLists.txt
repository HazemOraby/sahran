cmake_minimum_required(VERSION 3.16)
project(Sahran LANGUAGES CXX RC)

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
target_link_libraries(Sahran PRIVATE gdiplus dwmapi powrprof usp10 shell32 gdi32 advapi32)

add_executable(lid_test tests/lid_test.cpp)
target_link_options(lid_test PRIVATE -static)
target_link_libraries(lid_test PRIVATE powrprof advapi32)
