cmake_minimum_required(VERSION 3.16)
project(imweather LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

# The libraries are git submodules: third_party/json (settings, API replies) and third_party/imgui (the drawing)
if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/json/CMakeLists.txt" OR
   NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/imgui/imgui.h")
    message(FATAL_ERROR "A library is missing. The libraries are git submodules; run:\n"
                        "    git submodule update --init")
endif()
add_subdirectory(third_party/json)          # nlohmann_json::nlohmann_json
find_package(CURL)                          # fetching from the web (libcurl, and its development files)
if(NOT CURL_FOUND)
    message(FATAL_ERROR "libcurl's development files are missing. On Debian, Ubuntu and Raspberry Pi OS:\n"
                        "    sudo apt install libcurl4-openssl-dev")
endif()
find_package(Threads REQUIRED)

# Strict: every warning is an error, for the program and the tests alike (as in vtweather and rasfled2).
# -DIMWEATHER_STRICT=OFF keeps the warnings but lets the build finish (a newer compiler may warn about
# something an older one did not).
option(IMWEATHER_STRICT "Treat every compiler warning as an error" ON)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options(-Wall -Wextra)
    if(IMWEATHER_STRICT)
        add_compile_options(-Werror)
    endif()
endif()

# Everything that is not drawing: the map's data, the view, the radar, the GPS, the settings. No ImGui in it, so the
# tests run with no window and no screen.
add_library(imweather_core STATIC
    src/settings.cpp src/view.cpp src/request_policy.cpp src/fetch.cpp src/inflate.cpp src/png.cpp src/radar_frame.cpp
    src/radar_source.cpp src/radar_worker.cpp src/radar_scheduler.cpp src/radar_cache.cpp src/store.cpp src/radar_feed.cpp
    src/basemap.cpp src/map_detail.cpp src/coords.cpp src/my_places.cpp src/goto_search.cpp src/gps_feed.cpp src/place_labels.cpp src/car.cpp
    src/place_draft.cpp src/orientation.cpp src/rain_contours.cpp src/rain_colours.cpp src/scale.cpp src/commands.cpp src/grid_lines.cpp src/geometry.cpp src/map_geometry.cpp)
target_include_directories(imweather_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
# where to look for data/basemap.bin when it is not in the folder you run from
target_compile_definitions(imweather_core PUBLIC IMW_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(imweather_core PUBLIC nlohmann_json::nlohmann_json CURL::libcurl Threads::Threads)

# The program: Dear ImGui (and its backends for a window of its own, GLFW and OpenGL, and for imterm's console) and the drawing.
# Without GLFW or OpenGL only the library and its tests are built.
option(IMWEATHER_APP "Build the program (needs GLFW and OpenGL)" ON)
if(IMWEATHER_APP)
    find_package(glfw3 QUIET)
    find_package(OpenGL QUIET)
    if(NOT glfw3_FOUND OR NOT OpenGL_FOUND)
        message(WARNING "GLFW or OpenGL development files not found: the program is not built (only the tests). On Debian, Ubuntu and\n"
                        "Raspberry Pi OS:  sudo apt install libglfw3-dev libgl-dev")
        set(IMWEATHER_APP OFF)
    endif()
endif()
if(IMWEATHER_APP)
    # Dear ImGui: the submodule, unless -DIMWEATHER_IMGUI_DIR=... names another checkout (it builds with 1.91.9 and newer)
    set(IMWEATHER_IMGUI_DIR "" CACHE PATH "Use this Dear ImGui instead of third_party/imgui")
    if(IMWEATHER_IMGUI_DIR)
        set(IMGUI_DIR "${IMWEATHER_IMGUI_DIR}")
    else()
        set(IMGUI_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/imgui")
    endif()
    add_library(imweather_imgui STATIC
        ${IMGUI_DIR}/imgui.cpp ${IMGUI_DIR}/imgui_draw.cpp ${IMGUI_DIR}/imgui_tables.cpp ${IMGUI_DIR}/imgui_widgets.cpp
        ${IMGUI_DIR}/backends/imgui_impl_glfw.cpp ${IMGUI_DIR}/backends/imgui_impl_opengl3.cpp
        imterm_remote/imgui_impl_imterm.cpp)
    target_include_directories(imweather_imgui PUBLIC "${IMGUI_DIR}" "${IMGUI_DIR}/backends" "${CMAKE_CURRENT_SOURCE_DIR}/imterm_remote")
    target_compile_options(imweather_imgui PRIVATE -w)      # other people's code: its warnings are theirs
    target_link_libraries(imweather_imgui PUBLIC glfw OpenGL::GL ${CMAKE_DL_LIBS})
endif()

# a pretend GPS for trying imweather without a car
add_executable(gps_sim tools/gps_sim.cpp)
target_include_directories(gps_sim PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/tools")
target_link_libraries(gps_sim PRIVATE imweather_core)

if(IMWEATHER_APP)
    # the program without its main(), so that the tests can run it
    add_library(imweather_app STATIC src/app/app.cpp src/app/map_draw.cpp src/app/radar_draw.cpp src/app/overlay_draw.cpp src/app/panels.cpp src/app/ui_font.cpp src/app/soft_render.cpp src/app/headless.cpp)
    target_include_directories(imweather_app PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
    target_link_libraries(imweather_app PUBLIC imweather_core imweather_imgui)
    add_executable(imweather src/app/main.cpp)
    target_link_libraries(imweather PRIVATE imweather_app)
endif()

# the map maker: turns Natural Earth's GeoJSON into data/basemap.bin (see tools/get_natural_earth.sh)
add_executable(make_basemap tools/make_basemap.cpp)
target_link_libraries(make_basemap PRIVATE imweather_core)

# tests: cmake --build build && ctest --test-dir build --output-on-failure
# -DIMWEATHER_TESTS=OFF skips the test programs.
option(IMWEATHER_TESTS "Build the test programs" ON)
if(IMWEATHER_TESTS)
enable_testing()
set(IMW_TEST_DEFS IMW_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data" IMW_TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/data"
    IMW_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
# name of the test program (tests/<name>.cpp, built as imweather_<name>)
foreach(name tests fetch_tests png_tests radar_frame_tests worker_tests feed_tests store_tests gps_tests gps_sim_tests
        basemap_tests my_places_tests car_tests orientation_tests goto_tests rain_tests places_tests scale_tests grid_tests geometry_tests map_geometry_tests)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/${name}.cpp")
        add_executable(imweather_${name} tests/${name}.cpp)
        target_include_directories(imweather_${name} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}/tools")
        target_compile_definitions(imweather_${name} PRIVATE ${IMW_TEST_DEFS})
        target_link_libraries(imweather_${name} PRIVATE imweather_core)
        add_test(NAME imweather_${name} COMMAND imweather_${name})
    endif()
endforeach()
if(IMWEATHER_APP)
    add_executable(imweather_app_tests tests/app_tests.cpp)
    target_include_directories(imweather_app_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    target_compile_definitions(imweather_app_tests PRIVATE ${IMW_TEST_DEFS})
    target_link_libraries(imweather_app_tests PRIVATE imweather_app)
    add_test(NAME imweather_app_tests COMMAND imweather_app_tests)
endif()
endif()  # IMWEATHER_TESTS
