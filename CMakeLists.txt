cmake_minimum_required(VERSION 3.16)
project(Osprey LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets)
find_package(OpenSSL REQUIRED)
find_package(SQLite3 REQUIRED)

set(OSPREY_CORE_SOURCES
    src/core/TrustStore.cpp
    src/core/HashScanner.cpp
    src/core/HeuristicScanner.cpp
    src/core/ClamAvScanner.cpp
    src/core/QuarantineManager.cpp
    src/core/PersistenceChecker.cpp
    src/core/RealtimeMonitor.cpp
    src/core/ScanEngine.cpp
)

add_executable(osprey
    main.cpp
    src/ui/MainWindow.cpp
    src/ui/MainWindow.h
    ${OSPREY_CORE_SOURCES}
)

target_include_directories(osprey PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(osprey PRIVATE
    Qt${QT_VERSION_MAJOR}::Widgets
    OpenSSL::Crypto
    SQLite::SQLite3
)

install(TARGETS osprey RUNTIME DESTINATION bin)
