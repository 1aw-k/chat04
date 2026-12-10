#include "client/clientwindow.h"
#include "server/serverwindow.h"

#include <QApplication>
#include <QGuiApplication>
#include <QScreen>

int main(int argc, char *argv[])
{
    QApplication application(argc, argv);
    QApplication::setApplicationName(QStringLiteral("Qt 多用户聊天室"));

    ServerWindow serverWindow;
    ClientWindow clientWindow1(QStringLiteral("陈彤彤1"));
    ClientWindow clientWindow2(QStringLiteral("陈彤彤2"));
    ClientWindow clientWindow3(QStringLiteral("陈彤彤3"));

    const QRect available = QGuiApplication::primaryScreen()->availableGeometry();
    const int left = available.left();
    const int top = available.top();

    serverWindow.move(left + 20, top + 20);
    clientWindow1.move(left + 60, top + 60);
    clientWindow2.move(left + 100, top + 100);
    clientWindow3.move(left + 140, top + 140);

    serverWindow.show();
    clientWindow1.show();
    clientWindow2.show();
    clientWindow3.show();

    return application.exec();
}
