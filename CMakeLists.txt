cmake_minimum_required(VERSION 3.20)
project(pdp1120 CXX)

set(CMAKE_CXX_STANDARD 26)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# The emulator is compute-heavy; an unoptimized default build makes the GUI
# feel sluggish. Explicit build types still override this.
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

file(GLOB_RECURSE CORE_SOURCES CONFIGURE_DEPENDS
  ${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp
)
list(REMOVE_ITEM CORE_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp)

add_library(pdp11_core STATIC ${CORE_SOURCES})
target_include_directories(pdp11_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)

add_executable(${PROJECT_NAME} src/main.cpp)
target_link_libraries(${PROJECT_NAME} PRIVATE pdp11_core)

option(PLUTO_BUILD_GUI "Build the Qt 6 graphical console" ON)
if(PLUTO_BUILD_GUI)
  find_package(Qt6 QUIET COMPONENTS Widgets)
  if(Qt6_FOUND)
    qt_standard_project_setup()
    qt_add_executable(pdp1120-gui
      ${CMAKE_CURRENT_SOURCE_DIR}/frontend/main.cpp
      ${CMAKE_CURRENT_SOURCE_DIR}/frontend/main_window.cpp
      ${CMAKE_CURRENT_SOURCE_DIR}/frontend/console_widget.cpp
    )
    target_include_directories(pdp1120-gui PRIVATE
      ${CMAKE_CURRENT_SOURCE_DIR}/frontend
    )
    target_link_libraries(pdp1120-gui PRIVATE pdp11_core Qt6::Widgets)
    target_compile_definitions(pdp1120-gui PRIVATE PLUTO_GUI_ENABLED)
  else()
    message(STATUS "Qt6 Widgets not found; skipping pdp1120-gui")
  endif()
else()
  message(STATUS "PLUTO_BUILD_GUI=OFF; skipping pdp1120-gui")
endif()
