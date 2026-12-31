#include "viewer.h"
#include <QApplication>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QPointer>
#include <QPushButton>
#include <QTimer>
#include <QWebEngineFullScreenRequest>
#include <QWebEngineNavigationRequest>
#include <QWebEngineScript>
#include <QWebEngineSettings>
#include <QWebEngineView>

bool validPeer(const QUrl &url) {
    return url.isValid() && url.scheme() == "https" && !url.host().isEmpty() &&
           url.userInfo().isEmpty() && url.port(443) > 0;
}

bool samePeer(const QUrl &peer, const QUrl &target) {
    return validPeer(target) && target.host() == peer.host() && target.port(443) == peer.port(443);
}

Viewer::Viewer(const QUrl &url) : peer(url) {
    setWindowTitle(peer.host() + " — TailRemote");
    resize(1280, 820);
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    bar = new QWidget(this);
    auto *row = new QHBoxLayout(bar);
    row->setContentsMargins(14, 7, 12, 7);
    row->setSpacing(12);
    bar->setStyleSheet(R"(
        QWidget { background: #161a21; color: #d8e0ee; font-size: 13px; }
        QPushButton { background: #303744; border-radius: 5px; padding: 6px 12px; }
        QPushButton:hover { background: #414b5e; }
        QPushButton:checked { background: #275a51; color: #b5ffdf; }
        QPushButton:disabled { color: #8993a1; }
    )");
    row->addWidget(new QLabel(peer.host(), bar));
    status = new QLabel(bar);
    row->addWidget(status);
    row->addStretch();
    row->addWidget(new QLabel("Release  Ctrl + Alt + Super + Esc", bar));
    toggle = new QPushButton("Capture Input", bar);
    toggle->setObjectName("capture");
    toggle->setCheckable(true);
    toggle->setEnabled(shortcuts.supported());
    toggle->setFocusPolicy(Qt::NoFocus);
    row->addWidget(toggle);
    expand = new QPushButton(bar);
    expand->setObjectName("fullscreen");
    expand->setFocusPolicy(Qt::NoFocus);
    row->addWidget(expand);
    layout->addWidget(bar);
    web = new QWebEngineView(this);
    web->setContextMenuPolicy(Qt::NoContextMenu);
    web->settings()->setAttribute(QWebEngineSettings::PlaybackRequiresUserGesture, false);
    web->settings()->setAttribute(QWebEngineSettings::FullScreenSupportEnabled, true);
    layout->addWidget(web, 1);
    auto *page = web->page();
    connect(page, &QWebEnginePage::navigationRequested, this,
            [this](QWebEngineNavigationRequest &request) {
                if (!samePeer(peer, request.url())) request.reject();
            });
    connect(page, &QWebEnginePage::fullScreenRequested, this,
            [this](QWebEngineFullScreenRequest request) {
                if (request.toggleOn() && !samePeer(peer, request.origin())) {
                    request.reject();
                    return;
                }
                request.accept();
                fullscreen(request.toggleOn());
            });
    connect(expand, &QPushButton::clicked, this, [this] {
        const bool enter = !full;
        if (!enter) web->triggerPageAction(QWebEnginePage::ExitFullScreen);
        fullscreen(enter);
    });
    connect(toggle, &QPushButton::toggled, this, [this](bool enabled) {
        if (enabled)
            web->setFocus();
        else
            release();
        updateBar();
    });
    connect(web, &QWebEngineView::loadStarted, this, [this] {
        toggle->setChecked(false);
        fullscreen(false);
    });
    connect(web, &QWebEngineView::renderProcessTerminated, this, [this] {
        toggle->setChecked(false);
        status->setText("Viewer stopped");
    });
    auto *timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, &Viewer::poll);
    timer->start(100);
    qApp->installEventFilter(this);
    updateBar();
}

void Viewer::connectToPeer() { web->load(peer); }

Viewer::~Viewer() {
    qApp->removeEventFilter(this);
    shortcuts.release();
}

void Viewer::fullscreen(bool on) {
    if (full == on) return;
    full = on;
    if (on)
        showFullScreen();
    else
        showNormal();
    updateBar();
}

void Viewer::updateBar() {
    const bool captured = shortcuts.active();
    bar->setVisible(!full || !captured);
    expand->setText(full ? "Exit full screen" : "Full screen");
    status->setText(!shortcuts.supported()  ? "Capture unavailable"
                    : !toggle->isChecked()  ? "Local shortcuts"
                    : captured              ? "Capturing"
                    : shortcuts.requested() ? "Waiting for compositor"
                                            : "Paused · click the remote desktop");
}

void Viewer::release() {
    if (shortcuts.requested()) {
        shortcuts.release();
        // TailRemote already resets held keys and mouse buttons on window blur.
        web->page()->runJavaScript("window.dispatchEvent(new Event('blur'))",
                                   QWebEngineScript::ApplicationWorld);
    }
    updateBar();
}

bool Viewer::eventFilter(QObject *object, QEvent *event) {
    if (object == this && (event->type() == QEvent::WindowDeactivate || event->type() == QEvent::Hide))
        release();
    if (toggle->isChecked() && isActiveWindow() &&
        (event->type() == QEvent::KeyPress || event->type() == QEvent::ShortcutOverride)) {
        auto *key = static_cast<QKeyEvent *>(event);
        constexpr auto chord = Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier;
        if (key->key() == Qt::Key_Escape && (key->modifiers() & chord) == chord) {
            key->accept();
            if (event->type() == QEvent::KeyPress) toggle->setChecked(false);
            return true;
        }
    }
    return false;
}

void Viewer::poll() {
    if (!toggle->isChecked()) return;
    if (!isActiveWindow() || !isVisible() || !samePeer(peer, web->url())) {
        release();
        return;
    }
    // Fail open for the local keyboard if the renderer stops responding.
    if (pending) {
        if (freshness.elapsed() > 500) release();
        return;
    }
    pending = true;
    freshness.restart();
    web->page()->runJavaScript(R"JS(
        (() => {
            const stage = document.getElementById('stage');
            const video = document.getElementById('screen');
            return !!(stage && document.hasFocus() && !document.hidden &&
                      stage === document.activeElement &&
                      document.getElementById('connection')?.hidden &&
                      !document.querySelector('dialog[open]') &&
                      video?.srcObject?.active && video.videoWidth && !video.paused);
        })()
    )JS",
                               QWebEngineScript::ApplicationWorld,
                               [self = QPointer<Viewer>(this)](const QVariant &ready) {
                                   if (!self) return;
                                   self->pending = false;
                                   if (!ready.toBool() || self->freshness.elapsed() > 500 ||
                                       !self->toggle->isChecked() || !self->isActiveWindow() ||
                                       !self->isVisible() || !samePeer(self->peer, self->web->url())) {
                                       self->release();
                                       return;
                                   }
                                   self->shortcuts.request(self->windowHandle());
                                   self->updateBar();
                               });
}
