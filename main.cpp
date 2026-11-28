#include "ui/MainWindow.h"
#include "core/Types.h"

#include <QApplication>

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    QApplication::setApplicationName("osprey");
    QApplication::setOrganizationName("Osprey");

    qRegisterMetaType<osprey::Finding>("osprey::Finding");
    qRegisterMetaType<osprey::ScanStats>("osprey::ScanStats");

    osprey::MainWindow window;
    window.show();
    return app.exec();
}
