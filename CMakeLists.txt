cmake_minimum_required(VERSION 3.21)
project(dragshelf VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Gui Qml Quick QuickControls2 QuickEffects Network Concurrent)

qt_policy(SET QTP0004 NEW)

qt_add_executable(dragshelf
    src/main.cpp
)

# M3.qml is the QML-side design token layer (colour roles, typography,
# shape/spacing scales) consumed by the components in qml/components/.
set_source_files_properties(qml/M3.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_add_qml_module(dragshelf
    URI DragShelf
    VERSION 1.0
    QML_FILES
        qml/Main.qml
        qml/M3.qml
        qml/components/KeyCap.qml
        qml/components/MaterialIcon.qml
        qml/components/SearchField.qml
        qml/components/StyledRect.qml
        qml/components/StyledText.qml
    RESOURCES
        assets/fonts/GoogleSansFlex.ttf
        assets/fonts/MaterialSymbolsRounded.ttf
        themes/catppuccin-mocha.json
        themes/gruvbox-dark.json
        themes/nord.json
    SOURCES
        src/fileindexmodel.h
        src/fileindexmodel.cpp
        src/theme.h
        src/theme.cpp
)

target_include_directories(dragshelf PRIVATE src)

target_link_libraries(dragshelf PRIVATE
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::QuickEffects
    Qt6::Network
    Qt6::Concurrent
)

install(TARGETS dragshelf RUNTIME DESTINATION bin)
