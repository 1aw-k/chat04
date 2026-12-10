#include "clientwindow.h"

#include <QApplication>

int main(int argc, char *argv[])
{
    QApplication application(argc, argv);
    QApplication::setApplicationName(QStringLiteral("Qt 多人聊天室客户端"));

    ClientWindow window;
    window.show();

    return application.exec();
}
