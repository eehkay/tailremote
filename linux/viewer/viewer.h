#pragma once
#include "shortcuts.h"
#include <QElapsedTimer>
#include <QWidget>
#include <QUrl>

class QLabel;
class QPushButton;
class QWebEngineView;

bool validPeer(const QUrl &url);
bool samePeer(const QUrl &peer, const QUrl &target);

class Viewer : public QWidget {
  public:
    explicit Viewer(const QUrl &peer);
    ~Viewer() override;
    void connectToPeer();

  protected:
    bool eventFilter(QObject *object, QEvent *event) override;

  private:
    void poll();
    void release();
    void updateBar();
    void fullscreen(bool on);

    const QUrl peer;
    Shortcuts shortcuts;
    QWidget *bar;
    QWebEngineView *web;
    QLabel *status;
    QPushButton *toggle;
    QPushButton *expand;
    QElapsedTimer freshness;
    bool pending = false;
    bool full = false;
};
