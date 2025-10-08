#include <QApplication>
#include "MainWindow.h"

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    // CLI flags (simple): --port=XXXX  --window=N  --total-only
    quint16 port = 1234;
    int windowSecs = 180;
    bool totalOnly = false;
    for (int i=1;i<argc;++i) {
        QString a = argv[i];
        if (a.startsWith("--port=")) port = a.mid(7).toUShort();
        else if (a.startsWith("--window=")) windowSecs = a.mid(9).toInt();
        else if (a == "--total-only") totalOnly = true;
    }
    MainWindow w(port, windowSecs, totalOnly);
    w.show();
    return app.exec();
}
