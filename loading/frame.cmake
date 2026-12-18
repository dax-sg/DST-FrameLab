# Compile the original two C translation units with the same Clang ABI/options as FrameLab.
set_source_files_properties(src/fastjump.cpp PROPERTIES
    COMPILE_DEFINITIONS "dst_plugin_init=dst_jump_init;dst_plugin_get_info=dst_jump_info")
function(build_role role name folder)
    set(base "${PROJECT_SOURCE_DIR}/../${role}")
    file(GLOB_RECURSE source_deps CONFIGURE_DEPENDS "${base}/src/*")
    set(objects)
    foreach(unit framelab arena)
        set(obj "${CMAKE_CURRENT_BINARY_DIR}/${role}_${unit}.o")
        add_custom_command(OUTPUT "${obj}"
            COMMAND "${FL_ZIG}" cc -O3 -std=c11 -target x86_64-windows-gnu
            -DFL_LOCAL_MOD=1 -DFL_BUNDLED_LOADING -fno-strict-aliasing -ffp-contract=off -Wall -Wextra
            -Werror -fno-ident -c "${base}/src/${unit}.c" -o "${obj}"
            DEPENDS ${source_deps} VERBATIM)
        list(APPEND objects "${obj}")
    endforeach()
    add_library(${name} SHARED ${objects} src/embedded.cpp src/loadprof.cpp src/zip_cache.cpp
        src/join768513.cpp src/catalog.cpp src/profiler.cpp src/ram_store.cpp)
    target_compile_definitions(${name} PRIVATE _WIN32_WINNT=0x0A00)
    target_include_directories(${name} PRIVATE include "${CMAKE_BINARY_DIR}/generated")
    target_link_libraries(${name} PRIVATE miniz bcrypt psapi libdeflate_static)
    if(role STREQUAL "client")
        target_sources(${name} PRIVATE src/fastjump.cpp src/world768513.cpp src/client768513.cpp
            src/anim_cache.cpp src/engine768513.cpp src/shaders.cpp)
        target_compile_definitions(${name} PRIVATE FL_LOADING_CLIENT)
        target_link_libraries(${name} PRIVATE minhook)
    endif()
    target_compile_options(${name} PRIVATE -Wall -Wextra -Wpedantic)
    set_target_properties(${name} PROPERTIES PREFIX "")
    target_link_options(${name} PRIVATE -s -static -static-libgcc -static-libstdc++ -Wl,--no-insert-timestamp)
    set(dest "mods/${folder}")
    install(FILES scripts/framelab_world.lua DESTINATION "${dest}")
    install(TARGETS ${name} RUNTIME DESTINATION "${dest}")
    install(DIRECTORY "${base}/localmod/${folder}/" DESTINATION "${dest}" FILES_MATCHING PATTERN "*.lua" PATTERN "*.json" PATTERN "modicon.xml" PATTERN "modicon.tex")
    install(DIRECTORY "${base}/licenses/" DESTINATION "${dest}/licenses")
    install(FILES "${base}/localmod/NOTICE.txt" DESTINATION "${dest}")
    install(FILES third_party/miniz/LICENSE DESTINATION "${dest}/licenses" RENAME miniz.txt)
    install(FILES third_party/libdeflate/COPYING DESTINATION "${dest}/licenses" RENAME libdeflate.txt)
    if(role STREQUAL "client")
        install(FILES third_party/minhook/LICENSE.txt DESTINATION "${dest}/licenses" RENAME minhook.txt)
    endif()
endfunction()
build_role(client FrameLabClient FrameLabClient)
build_role(server FrameLabWorld FrameLab)
