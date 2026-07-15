#include "mainwindow.h"
#include "traycontroller.h"

#include <QApplication>
#include <QMessageBox>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);

    // A menu-bar app must remain alive when its optional window or capture
    // overlay closes. The tray menu provides the explicit Quit action.
    a.setQuitOnLastWindowClosed(false);

    MainWindow w;
    TrayController trayController(&w);

    if (!trayController.show()) {
        // Avoid leaving the user with an invisible process on a platform or
        // desktop environment that does not provide a system tray.
        a.setQuitOnLastWindowClosed(true);
        w.show();
        QMessageBox::warning(&w,
                             QObject::tr("System tray unavailable"),
                             QObject::tr("SnipText could not find a system tray, so it will "
                                         "open as a regular window."));
    }

    return a.exec();
}
