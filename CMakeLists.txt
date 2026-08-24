cmake_minimum_required(VERSION 3.21)
project(caelestia-file-search VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Gui Qml Quick QuickControls2)

qt_policy(SET QTP0004 NEW)

qt_add_executable(caelestia-file-search
    src/main.cpp
)

qt_add_qml_module(caelestia-file-search
    URI Caelestia.FileSearch
    VERSION 1.0
    QML_FILES qml/Main.qml
    SOURCES
        src/fileindexmodel.h
        src/fileindexmodel.cpp
    NO_RESOURCE_TARGET_PATH
)

target_include_directories(caelestia-file-search PRIVATE src)

target_link_libraries(caelestia-file-search PRIVATE
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
)

install(TARGETS caelestia-file-search RUNTIME DESTINATION bin)
install(FILES assets/caelestia-file-search.desktop DESTINATION share/applications)
