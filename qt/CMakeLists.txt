cmake_minimum_required(VERSION 3.21)
project(talktofit_exercises VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 6.8 REQUIRED COMPONENTS Quick Quick3D QuickControls2)
qt_standard_project_setup(REQUIRES 6.8)

qt_add_executable(talktofit-exercises
  src/main.cpp
)

qt_add_qml_module(talktofit-exercises
  URI TalktoFit
  VERSION 1.0
  QML_FILES
    qml/Main.qml
    qml/PlayerView.qml
  SOURCES
    src/vmath.h
    src/exerciseasset.h src/exerciseasset.cpp
    src/exerciseclip.h src/exerciseclip.cpp
    src/exerciseplayer.h src/exerciseplayer.cpp
    src/exercisegeometry.h src/exercisegeometry.cpp
)

qt_add_resources(talktofit-exercises shaders
  PREFIX /
  FILES shaders/flat.vert shaders/backdrop.frag shaders/shadow.frag
)

# The whole data folder of this repository, as :/data. BIG_RESOURCES writes
# it straight into an object file instead of a C++ source of a gigabyte.
set(TTF_DATA "${CMAKE_CURRENT_SOURCE_DIR}/../data")
file(GLOB_RECURSE ttf_data_files CONFIGURE_DEPENDS "${TTF_DATA}/*")
list(FILTER ttf_data_files EXCLUDE REGEX "/\\.DS_Store$")
qt_add_resources(talktofit-exercises data
  PREFIX /data
  BASE "${TTF_DATA}"
  BIG_RESOURCES
  FILES ${ttf_data_files}
)

target_include_directories(talktofit-exercises PRIVATE src)

target_link_libraries(talktofit-exercises PRIVATE Qt6::Quick Qt6::Quick3D Qt6::QuickControls2)

set_target_properties(talktofit-exercises PROPERTIES
  MACOSX_BUNDLE TRUE
  MACOSX_BUNDLE_GUI_IDENTIFIER app.talktofit.exercises.qt
)
