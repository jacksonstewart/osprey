QT += core testlib

CONFIG += c++17 warn_on console
TARGET = test_osprey
TEMPLATE = app

INCLUDEPATH += $$PWD/../src

HEADERS += \
    ../src/core/Types.h \
    ../src/core/TrustStore.h \
    ../src/core/HashScanner.h \
    ../src/core/HeuristicScanner.h \
    ../src/core/ClamAvScanner.h \
    ../src/core/QuarantineManager.h \
    ../src/core/PersistenceChecker.h \
    ../src/core/RealtimeMonitor.h \
    ../src/core/ScanEngine.h

SOURCES += \
    test_osprey.cpp \
    ../src/core/TrustStore.cpp \
    ../src/core/HashScanner.cpp \
    ../src/core/HeuristicScanner.cpp \
    ../src/core/ClamAvScanner.cpp \
    ../src/core/QuarantineManager.cpp \
    ../src/core/PersistenceChecker.cpp \
    ../src/core/RealtimeMonitor.cpp \
    ../src/core/ScanEngine.cpp

LIBS += -lcrypto -lsqlite3
