# The programs can use QJSEngine from Qt 5.15. The signature debugger of the GUI
# needs Qt's private headers then (DIE_SCRIPT_CACHE, see die_script.cmake); where they
# are missing or not wanted, the GUI stays with Qt Script and Qt Script Tools.
find_package(Qt5Qml 5.15 QUIET)
option(DIE_QT5_QML "Run the signatures with QJSEngine instead of Qt Script" ${Qt5Qml_FOUND})
set(DIE_QT5_QML_GUI_DEFAULT OFF)
if(Qt5Qml_FOUND AND TARGET Qt5::QmlPrivate)
    if(DEFINED DIE_SCRIPT_CACHE)
        set(DIE_QT5_QML_GUI_DEFAULT ${DIE_SCRIPT_CACHE})
    elseif(WIN32 OR APPLE)
        set(DIE_QT5_QML_GUI_DEFAULT ON)
    endif()
endif()
option(DIE_QT5_QML_GUI "Run the signatures of the GUI with QJSEngine instead of Qt Script" ${DIE_QT5_QML_GUI_DEFAULT})

if(DIE_QT5_QML OR (DIE_BUILD_GUI AND DIE_QT5_QML_GUI))
    list(APPEND DIE_QT_COMPONENTS Qml)
endif()
if(NOT DIE_QT5_QML OR (DIE_BUILD_GUI AND NOT DIE_QT5_QML_GUI))
    list(APPEND DIE_QT_COMPONENTS Script)
endif()
if(DIE_BUILD_GUI AND NOT DIE_QT5_QML_GUI)
    list(APPEND DIE_QT_COMPONENTS ScriptTools)
endif()

# A parent project may already have loaded Widgets alone.
if(Qml IN_LIST DIE_QT_COMPONENTS)
    find_package(Qt5 5.15 REQUIRED COMPONENTS ${DIE_QT_COMPONENTS})
else()
    find_package(Qt5 REQUIRED COMPONENTS ${DIE_QT_COMPONENTS})
endif()
