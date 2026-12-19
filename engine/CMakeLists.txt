# Nice Rack engine: Kiwi connections, WDSP, TCI, Hearing test and recording (ADR 0010).

add_library(kiwirack_core STATIC
    src/kiwi/KiwiProtocol.h       src/kiwi/KiwiProtocol.cpp
    src/kiwi/KiwiClient.h         src/kiwi/KiwiClient.cpp
    src/tci/TciParser.h           src/tci/TciParser.cpp
    src/tci/TciClient.h           src/tci/TciClient.cpp
    src/radio/RadioLink.h         src/radio/RadioLink.cpp
    src/radio/FlexProtocol.h      src/radio/FlexProtocol.cpp
    src/radio/FlexClient.h        src/radio/FlexClient.cpp
    src/radio/HamlibProtocol.h    src/radio/HamlibProtocol.cpp
    src/radio/HamlibClient.h      src/radio/HamlibClient.cpp
    src/dsp/Demodulator.h         src/dsp/Demodulator.cpp
    src/hearing/HearingMeter.h    src/hearing/HearingMeter.cpp
    src/record/WavWriter.h        src/record/WavWriter.cpp
    src/record/OverFiles.h        src/record/OverFiles.cpp
    src/rack/MasterVfo.h          src/rack/MasterVfo.cpp
    src/rack/FrontEnd.h           src/rack/FrontEnd.cpp
    src/rack/Rack.h               src/rack/Rack.cpp
    src/rack/RackConfig.h         src/rack/RackConfig.cpp
    src/rack/RackServer.h         src/rack/RackServer.cpp
    src/rack/RackStations.cpp
    src/dsp/Fft.h
    src/directory/StationDirectory.h  src/directory/StationDirectory.cpp
    src/audition/Audition.h       src/audition/Audition.cpp
)
target_include_directories(kiwirack_core PUBLIC src)
target_link_libraries(kiwirack_core PUBLIC Qt6::Core Qt6::Network Qt6::WebSockets wdsp)

add_executable(kiwi-rack-engine src/main.cpp)
target_link_libraries(kiwi-rack-engine PRIVATE kiwirack_core)
target_compile_definitions(kiwi-rack-engine PRIVATE PROJECT_VERSION="${NICERACK_VERSION}")
include(GNUInstallDirs)
install(TARGETS kiwi-rack-engine RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

# Test doubles: a fake Kiwi server and a fake TCI radio (HANDOFF Testing).
add_library(kiwirack_fakes STATIC
    tests/fakes/FakeKiwiServer.h  tests/fakes/FakeKiwiServer.cpp
    tests/fakes/FakeTciServer.h   tests/fakes/FakeTciServer.cpp
)
target_include_directories(kiwirack_fakes PUBLIC tests)
target_link_libraries(kiwirack_fakes PUBLIC kiwirack_core)

# Six fake Kiwis and a fake radio, to try the Front End with neither.
add_executable(kiwi-rack-demo-radios tests/demo_radios.cpp)
target_link_libraries(kiwi-rack-demo-radios PRIVATE kiwirack_core kiwirack_fakes)

foreach(t tst_kiwiprotocol tst_tciparser tst_mastervfo tst_hearing tst_overfiles tst_demodulator tst_rack tst_rackserver tst_stations tst_txaudition tst_radiolinks)
    add_executable(${t} tests/${t}.cpp)
    target_link_libraries(${t} PRIVATE kiwirack_core kiwirack_fakes Qt6::Test)
    add_test(NAME ${t} COMMAND ${t})
endforeach()
