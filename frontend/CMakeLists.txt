# Nice Rack, the Linux and Windows Front End: the six radio faces in Qt Quick 3D, fed by the engine.
find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Qml Quick Quick3D QuickControls2 WebSockets Multimedia Concurrent)

qt_standard_project_setup()

file(GLOB PANEL_SOURCES CONFIGURE_DEPENDS src/panel/*.cpp src/panel/*.h src/panel/layouts/*.cpp src/panel/layouts/*.h)

add_library(nicerack_panel STATIC ${PANEL_SOURCES})
target_include_directories(nicerack_panel PUBLIC src)
target_link_libraries(nicerack_panel PUBLIC Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::Quick3D Qt6::Concurrent Qt6::WebSockets Qt6::Multimedia)
target_compile_options(nicerack_panel PRIVATE $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wno-missing-field-initializers>)

file(GLOB RACK_SOURCES CONFIGURE_DEPENDS src/rack/*.cpp src/rack/*.h src/screens/*.cpp src/screens/*.h)
target_sources(nicerack_panel PRIVATE ${RACK_SOURCES})
# Brent's logos: the Hermanati seal printed on each tuning knob, and Six Ears on the rack ear.
qt_add_resources(nicerack_panel "logos" PREFIX "/logos" BASE assets/logos
    FILES assets/logos/hermanati-seal.png assets/logos/six-ears.png)

qt_add_executable(nicerack-snapshot src/app/snapshot.cpp)
target_link_libraries(nicerack-snapshot PRIVATE nicerack_panel)
qt_add_qml_module(nicerack-snapshot
    URI NiceRack
    VERSION 1.0
    QML_FILES qml/FaceNode.qml qml/FaceSnapshot.qml
    NO_RESOURCE_TARGET_PATH
)

# The Nice Rack window.
qt_add_executable(nicerack WIN32 src/app/main.cpp src/app/EngineStarter.cpp src/app/EngineStarter.h)
if(WIN32)
    # The window and taskbar icon (Qt takes the first icon resource of the program).
    target_sources(nicerack PRIVATE ${CMAKE_SOURCE_DIR}/packaging/windows/nicerack.rc)
endif()
target_link_libraries(nicerack PRIVATE nicerack_panel Qt6::QuickControls2)
# The app icon, built in so the window has it on every system, installed or not.
qt_add_resources(nicerack "appicon" PREFIX "/icon" BASE assets/icon
    FILES assets/icon/nicerack-16.png assets/icon/nicerack-32.png assets/icon/nicerack-48.png
          assets/icon/nicerack-64.png assets/icon/nicerack-128.png assets/icon/nicerack-256.png)
# Shown in Help > About.
target_compile_definitions(nicerack PRIVATE NICERACK_VERSION="${NICERACK_VERSION}")
qt_add_qml_module(nicerack
    URI NiceRackApp
    VERSION 1.0
    QML_FILES qml/Main.qml qml/FaceNode.qml qml/StationPicker.qml qml/Lamp.qml qml/RecordButton.qml qml/HelpDialogs.qml qml/SettingsDialog.qml qml/AudioCheck.qml qml/SetupStep.qml qml/TopButton.qml qml/TuneConfirmDialog.qml qml/TxAuditionOverlay.qml
    NO_RESOURCE_TARGET_PATH
)
include(GNUInstallDirs)
install(TARGETS nicerack RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
if(UNIX AND NOT APPLE)
    install(FILES ${CMAKE_SOURCE_DIR}/packaging/linux/nicerack.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
    install(FILES ${CMAKE_SOURCE_DIR}/packaging/linux/nicerack.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
    # Drawn for each size: the small ones show the Six Ears mark alone, so it stays readable.
    foreach(size 16 24 32 48 64 128 256 512)
        install(FILES ${CMAKE_SOURCE_DIR}/packaging/linux/hicolor/nicerack-${size}.png
            DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/${size}x${size}/apps RENAME nicerack.png)
    endforeach()
endif()
