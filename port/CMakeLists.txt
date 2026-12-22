# Game Title (original Xbox), statically recompiled

cmake_minimum_required(VERSION 3.25)
project(game LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY MultiThreaded)  # a player's PC may have no Visual C++ runtime

# the SDK: sdk/ here, two folders up inside the SDK's templates, a checkout beside this repository, else downloaded
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/sdk/cmake/XbeRecomp.cmake)
    set(SDK ${CMAKE_CURRENT_SOURCE_DIR}/sdk)
elseif(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/../../cmake/XbeRecomp.cmake)
    set(SDK ${CMAKE_CURRENT_SOURCE_DIR}/../..)
elseif(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/../XboxXBE-Recomp/cmake/XbeRecomp.cmake)
    set(SDK ${CMAKE_CURRENT_SOURCE_DIR}/../XboxXBE-Recomp)
else()
    include(FetchContent)
    FetchContent_Declare(xbe_sdk GIT_REPOSITORY https://github.com/TGP482/XboxXBE-Recomp.git GIT_TAG main)
    FetchContent_MakeAvailable(xbe_sdk)
    set(SDK ${xbe_sdk_SOURCE_DIR})
endif()
include(${SDK}/cmake/XbeRecomp.cmake)

file(GLOB XBE_HOST_SOURCES CONFIGURE_DEPENDS src/*/*.cpp)
list(FILTER XBE_HOST_SOURCES EXCLUDE REGEX "/src/game/")

# partitions as xbe_symbols wrote them into config/game.toml
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS config/game.toml)
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/config/game.toml)
    file(STRINGS config/game.toml GAME_PARTITIONS REGEX "^partitions *=")
    string(REGEX MATCH "[0-9]+" GAME_PARTITIONS "${GAME_PARTITIONS}")
endif()
# no config yet: build.bat writes it with xbe_symbols, the change reconfigures
if(NOT GAME_PARTITIONS)
    set(GAME_PARTITIONS 8)
endif()

# target name = GAME_EXE in build.bat, xbe = GAME_XBE
add_xbe_image(ucc2_recomp default.xbe game.toml ${GAME_PARTITIONS} game)

# the build's version, as the log shows it, and the disc it runs, as common/find_game.cpp checks the player's
set(REPO ${CMAKE_CURRENT_SOURCE_DIR}/..)
set(INFO ${CMAKE_CURRENT_BINARY_DIR}/info)
execute_process(COMMAND ${CMAKE_COMMAND} -DXBE=${CMAKE_CURRENT_SOURCE_DIR}/assets/default.xbe -DOUT=${INFO}/xbe_digests.h
    -P ${REPO}/tools/xbe_digests.cmake COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND ${CMAKE_COMMAND} -DSRC=${REPO} -DOUT=${INFO}/version.h -P ${REPO}/tools/version.cmake)
add_custom_target(uc2_version ALL COMMAND ${CMAKE_COMMAND} -DSRC=${REPO} -DOUT=${INFO}/version.h -P ${REPO}/tools/version.cmake
    BYPRODUCTS ${INFO}/version.h VERBATIM)
add_dependencies(ucc2_recomp uc2_version)
target_include_directories(ucc2_recomp PRIVATE ${INFO})
target_link_libraries(ucc2_recomp PRIVATE comdlg32 shell32)
# paths as UTF-8 in the narrow calls, so a user name in any script works
target_link_options(ucc2_recomp PRIVATE -Wl,/manifest:embed,/manifestinput:${CMAKE_CURRENT_SOURCE_DIR}/config/exe.manifest)
