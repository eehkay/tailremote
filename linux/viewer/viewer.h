#pragma once
#include "shortcuts.h"
#include <QElapsedTimer>
#include <QWidget>
#include <QUrl>

class QLabel;
class QTimer;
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
    void resizeEvent(QResizeEvent *event) override;
    bool eventFilter(QObject *object, QEvent *event) override;

  private:
    void poll();
    void release();
    void buildBar();
    void updateBar();
    void fullscreen(bool on);

    const QUrl peer;
    Shortcuts shortcuts;
    QWidget *bar;
    QTimer *revealTimer;
    bool revealed = false;
    QWebEngineView *web;
    QLabel *host;
    QLabel *hint;
    QPushButton *toggle;
    QPushButton *expand;
    QElapsedTimer freshness;
    bool stopped = false;
    bool pending = false;
    bool full = false;
};
