QT += core gui widgets

CONFIG += c++17 warn_on
TARGET = osprey
TEMPLATE = app

INCLUDEPATH += $$PWD/src

HEADERS += \
    src/core/Types.h \
    src/core/TrustStore.h \
    src/core/HashScanner.h \
    src/core/HeuristicScanner.h \
    src/core/ClamAvScanner.h \
    src/core/QuarantineManager.h \
    src/core/PersistenceChecker.h \
    src/core/RealtimeMonitor.h \
    src/core/ScanEngine.h \
    src/ui/MainWindow.h

SOURCES += \
    main.cpp \
    src/core/TrustStore.cpp \
    src/core/HashScanner.cpp \
    src/core/HeuristicScanner.cpp \
    src/core/ClamAvScanner.cpp \
    src/core/QuarantineManager.cpp \
    src/core/PersistenceChecker.cpp \
    src/core/RealtimeMonitor.cpp \
    src/core/ScanEngine.cpp \
    src/ui/MainWindow.cpp

LIBS += -lcrypto -lsqlite3
