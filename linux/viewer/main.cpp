#include "viewer.h"
#include <QApplication>
#include <cstdio>

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    app.setApplicationName("TailRemote Viewer");
    const QUrl peer(app.arguments().value(1), QUrl::StrictMode);
    if (app.arguments().size() != 2 || !validPeer(peer)) {
        fprintf(stderr, "Usage: tailremote-viewer https://machine.tailnet.ts.net:7443\n");
        return 2;
    }
    Viewer viewer(peer);
    viewer.show();
    viewer.connectToPeer();
    return app.exec();
}
