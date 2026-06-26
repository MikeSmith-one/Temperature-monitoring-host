#include "FileClientDlg.h"
#include <QtWidgets/QApplication>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    FileClientDlg window;
    window.show();
    return app.exec();
}
