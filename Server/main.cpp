#include "FileServer.h"
#include <QCoreApplication>

int main(int argc, char* argv[])
{
    QCoreApplication app(argc, argv);

    FileServer server;

    return app.exec();
}
