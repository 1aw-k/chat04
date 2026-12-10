#include "serverwindow.h"

#include <QApplication>

int main(int argc, char *argv[])
{
    QApplication application(argc, argv);
    QApplication::setApplicationName(QStringLiteral("Qt 多人聊天室服务器"));

    ServerWindow window;
    window.show();

    return application.exec();
}
