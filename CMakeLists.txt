cmake_minimum_required(VERSION 3.15)
project(ZeroFootprintCorrector LANGUAGES CXX C)

# Set C++ standard
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Optimization flags for MSVC
if(MSVC)
    add_compile_options(/Os /MT /GS- /sdl-)
    add_link_options(/NODEFAULTLIB /ENTRY:mainCRTStartup /SUBSYSTEM:WINDOWS)
elseif(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    # MinGW / GCC extreme size optimization
    add_compile_options(-Os -ffunction-sections -fdata-sections -fno-exceptions -fno-rtti -fno-stack-protector)
    add_link_options(-mwindows -s -Wl,--gc-sections -nostartfiles -nodefaultlibs -nostdlib -e mainCRTStartup)
endif()

# Core Engine executable
add_executable(NeuroShift core_engine/main.cpp core_engine/resource.rc)

# To allow MessageBox without CRT, we need to link user32.lib and kernel32.lib
target_link_libraries(NeuroShift user32.lib kernel32.lib)
