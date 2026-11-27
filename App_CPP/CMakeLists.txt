cmake_minimum_required(VERSION 3.21)
project(InjectorPro VERSION 2.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_PREFIX_PATH "C:/Qt/6.8.3/msvc2022_64")
find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Widgets SerialPort PrintSupport)

set(SOURCES
    src/main.cpp
    src/Theme.h
    src/I18n.h            src/I18n.cpp
    src/Paths.h           src/Paths.cpp
    src/AppSettings.h     src/AppSettings.cpp
    src/CylinderGauge.h   src/CylinderGauge.cpp
    src/ScopeWidget.h     src/ScopeWidget.cpp
    src/InjectorDatabase.h src/InjectorDatabase.cpp
    src/PresetStore.h     src/PresetStore.cpp
    src/SafetyValidator.h
    src/SessionLogger.h   src/SessionLogger.cpp
    src/DeviceSimulator.h src/DeviceSimulator.cpp
    src/SerialLink.h      src/SerialLink.cpp
    src/ModePicker.h      src/ModePicker.cpp
    src/Dashboard.h
    src/Dashboard_ui.cpp
    src/Dashboard_coils.cpp
    src/Dashboard_profiles.cpp
    src/Dashboard_logic.cpp
    src/Dashboard_report.cpp
    src/Dashboard_theme.cpp
    app.rc
)

qt_add_executable(InjectorPro WIN32 ${SOURCES})
set_target_properties(InjectorPro PROPERTIES OUTPUT_NAME "Auto Test")

target_link_libraries(InjectorPro PRIVATE
    Qt6::Core Qt6::Gui Qt6::Widgets Qt6::SerialPort Qt6::PrintSupport)

if(MSVC)
    target_compile_options(InjectorPro PRIVATE /W3 /utf-8 /permissive-)
endif()
