#include <QApplication>
#include "MainWindow.h"
#include "Theme.h"

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    Theme::apply(app);
    MainWindow window;
    window.resize(1200, 700);
    window.show();
    return app.exec();
}