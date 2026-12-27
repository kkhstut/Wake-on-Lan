cmake_minimum_required(VERSION 3.20)
project(WakeOnLan VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Choose the type of build." FORCE)
endif()

add_executable(wol main.cpp)

if(WIN32)
    target_link_libraries(wol PRIVATE ws2_32)
    target_compile_definitions(wol PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)

    if(MSVC)
        target_compile_options(wol PRIVATE /utf-8 $<$<CONFIG:Release>:/O2>)
        set_property(TARGET wol PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

set_target_properties(wol PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)

# ==========================================
# 1. CMake Install 규칙 (설치 시 bin 폴더로 복사)
# ==========================================
install(TARGETS wol RUNTIME DESTINATION bin)

# ==========================================
# 2. CPack Windows 인스톨러(.exe) 및 PATH 자동 등록
# ==========================================
set(CPACK_PACKAGE_NAME "WakeOnLan")
set(CPACK_PACKAGE_VENDOR "MyTools")
set(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})
set(CPACK_PACKAGE_INSTALL_DIRECTORY "WakeOnLan")

# NSIS 인스톨러 설정 및 PATH 자동 추가 옵션 활성화
set(CPACK_GENERATOR "NSIS")
set(CPACK_NSIS_MODIFY_PATH ON)
set(CPACK_NSIS_DISPLAY_NAME "Wake-on-LAN CLI Tool")

include(CPack)