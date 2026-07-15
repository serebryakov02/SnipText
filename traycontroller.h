#ifndef TRAYCONTROLLER_H
#define TRAYCONTROLLER_H

#include <QObject>

class MainWindow;
class QMenu;
class QSystemTrayIcon;

class TrayController final : public QObject
{
    Q_OBJECT

public:
    explicit TrayController(MainWindow *mainWindow, QObject *parent = nullptr);

    // Shows the icon and returns false when the desktop has no system tray.
    bool show();

private:
    void showMainWindow();

    MainWindow *m_mainWindow;
    QMenu *m_menu;
    QSystemTrayIcon *m_trayIcon;
};

#endif // TRAYCONTROLLER_H
