cmake_minimum_required(VERSION 3.25)
project(BetterEditAndroid LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)
if(NOT ANDROID OR NOT ANDROID_ABI STREQUAL "arm64-v8a")
    message(FATAL_ERROR "This port targets Android arm64-v8a")
endif()
set(PORT_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/sources" CACHE PATH "Prepared upstream sources and dependency headers")
add_subdirectory("$ENV{GEODE_SDK}" geode)
set(BUILD_SHARED_LIBS OFF)
set(WOLFSSL_EXAMPLES OFF CACHE BOOL "" FORCE)
set(WOLFSSL_CRYPT_TESTS OFF CACHE BOOL "" FORCE)
set(WOLFSSL_ENCKEYS ON CACHE BOOL "" FORCE)
add_subdirectory("${PORT_SOURCES}/wolfssl" wolfssl EXCLUDE_FROM_ALL)
target_compile_definitions(wolfssl PUBLIC WOLFSSL_PUB_PEM_TO_DER)

file(GLOB gmd_files CONFIGURE_DEPENDS "${PORT_SOURCES}/gmd/src/*.cpp")
add_library(GMDPort SHARED ${gmd_files})
target_compile_definitions(GMDPort PRIVATE HJFOD_GMDAPI_EXPORTING)
target_include_directories(GMDPort PRIVATE "${PORT_SOURCES}/gmd/include")
target_link_libraries(GMDPort PRIVATE z)
configure_file("${PORT_SOURCES}/gmd/include/GMD.hpp" "api/hjfod.gmd-api/include/GMD.hpp" COPYONLY)

file(GLOB_RECURSE editor_files CONFIGURE_DEPENDS "${PORT_SOURCES}/betteredit/src/*.cpp")
list(FILTER editor_files EXCLUDE REGEX "/scrapped-features/")
add_library(BEPort SHARED ${editor_files})
target_include_directories(BEPort PRIVATE "${PORT_SOURCES}/deps" "${CMAKE_CURRENT_BINARY_DIR}/api" "${PORT_SOURCES}/betteredit/src")
target_compile_definitions(BEPort PRIVATE WOLFSSL_PUB_PEM_TO_DER)
target_link_libraries(BEPort PRIVATE GMDPort wolfssl)
foreach(id IN ITEMS cvolton.level-id-api alphalaneous.editortab_api)
    target_link_libraries(BEPort PRIVATE "${PORT_SOURCES}/deps/${id}/${id}.android64.so")
endforeach()

find_program(PORT_GEODE_CLI geode REQUIRED)
function(package_port target package_dir id)
    target_link_libraries(${target} PRIVATE geode-sdk)
    target_compile_definitions(${target} PRIVATE GEODE_MOD_ID="${id}")
    set_target_properties(${target} PROPERTIES PREFIX "" OUTPUT_NAME "${id}" SUFFIX ".android64.so")
    add_custom_target(${target}Package ALL
        COMMAND "${CMAKE_STRIP}" --strip-all -o "${CMAKE_CURRENT_BINARY_DIR}/package/${id}.android64.so" "$<TARGET_FILE:${target}>"
        COMMAND "${PORT_GEODE_CLI}" package new "${package_dir}"
                --output "${CMAKE_CURRENT_BINARY_DIR}/${id}.geode" --binary "${CMAKE_CURRENT_BINARY_DIR}/package/${id}.android64.so"
        DEPENDS ${target} VERBATIM)
endfunction()
file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/package")
package_port(GMDPort "${PORT_SOURCES}/gmd" hjfod.gmd-api)
package_port(BEPort "${PORT_SOURCES}/betteredit" hjfod.betteredit)

# This profile shares Tinker's live editor. Only manual backup UI and the classic
# controls are linked; Tinker supplies the editor tabs, clipboard and UI scaling.
set(classic "${CMAKE_CURRENT_SOURCE_DIR}/../classic-editor")
set(backup_src "${PORT_SOURCES}/betteredit/src/features/backups")
add_library(BETinker SHARED "${classic}/src/main.cpp" "${classic}/src/controls.cpp"
    "${backup_src}/Backup.cpp" "${backup_src}/BackupItem.cpp"
    "${backup_src}/BackupListPopup.cpp" "${backup_src}/BackupsUI.cpp")
target_compile_definitions(BETinker PRIVATE WINTER_TINKER_PROFILE)
target_include_directories(BETinker PRIVATE "${PORT_SOURCES}/betteredit/src"
    "${PORT_SOURCES}/deps" "${CMAKE_CURRENT_BINARY_DIR}/api")
target_link_libraries(BETinker PRIVATE GMDPort
    "${PORT_SOURCES}/deps/cvolton.level-id-api/cvolton.level-id-api.android64.so")
set(profile_dir "${CMAKE_CURRENT_BINARY_DIR}/tinker-profile")
foreach(file IN ITEMS mod.json about.md)
    configure_file("tinker/${file}" "${profile_dir}/${file}" COPYONLY)
endforeach()
foreach(file IN ITEMS LICENSE logo.png resources/backups.png resources/dailyLevelCorner-brown.png)
    configure_file("${PORT_SOURCES}/betteredit/${file}" "${profile_dir}/${file}" COPYONLY)
endforeach()
package_port(BETinker "${profile_dir}" venadix.betteredit-tinker)
