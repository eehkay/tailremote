#include "viewer.h"
#include <QApplication>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QWindow>
#include <QPointer>
#include <QResizeEvent>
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
    web = new QWebEngineView(this);
    web->setContextMenuPolicy(Qt::NoContextMenu);
    web->settings()->setAttribute(QWebEngineSettings::PlaybackRequiresUserGesture, false);
    web->settings()->setAttribute(QWebEngineSettings::FullScreenSupportEnabled, true);
    layout->addWidget(web, 1);
    buildBar();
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
        stopped = false;
        toggle->setChecked(false);
        fullscreen(false);
        updateBar();
    });
    connect(web, &QWebEngineView::renderProcessTerminated, this, [this] {
        stopped = true;
        toggle->setChecked(false);
        updateBar();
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

void Viewer::buildBar() {
    bar = new QWidget(this);
    bar->setObjectName("viewerBar");
    bar->setFixedHeight(32);
    bar->setStyleSheet(R"(
        #viewerBar { background: #111317; border-bottom: 1px solid #25282e; }
        QLabel, QPushButton { color: #d3d7de; font-size: 12px; background: transparent; }
        QLabel#host { font-weight: 600; }
        QLabel#hint { color: #9ca4b1; font-size: 11px; }
        QPushButton { border: none; border-radius: 5px; padding: 0 8px; }
        QPushButton:hover { background: #262a31; color: white; }
        QPushButton:checked { background: #2a2926; color: #e8c68e; }
        QPushButton:checked:hover { background: #3e362a; }
        QPushButton:disabled { color: #8993a1; }
        #closeViewer:hover { background: #b53745; }
        #closeViewer:pressed { background: #902b36; }
        #divider { background: #333740; }
    )");
    auto *row = new QHBoxLayout(bar);
    row->setContentsMargins(11, 0, 4, 0);
    row->setSpacing(6);

    auto *monitor = new QLabel(bar);
    monitor->setPixmap(QIcon(":/viewer/icons/monitor.svg").pixmap(QSize(16, 16), devicePixelRatioF()));
    row->addWidget(monitor);
    host = new QLabel(bar);
    host->setObjectName("host");
    host->setTextFormat(Qt::PlainText);
    host->setToolTip(peer.authority());
    host->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    row->addWidget(host, 1);
    hint = new QLabel(bar);
    hint->setObjectName("hint");
    row->addWidget(hint);

    toggle = new QPushButton(bar);
    toggle->setObjectName("capture");
    toggle->setCheckable(true);
    toggle->setIconSize(QSize(20, 16));
    toggle->setIcon(QIcon(":/viewer/icons/keyboard.svg"));
    row->addWidget(toggle);
    auto *divider = new QWidget(bar);
    divider->setObjectName("divider");
    divider->setFixedSize(1, 14);
    row->addWidget(divider);
    expand = new QPushButton(bar);
    expand->setObjectName("fullscreen");
    expand->setIconSize(QSize(16, 16));
    expand->setFixedWidth(28);
    row->addWidget(expand);
    auto *dismiss = new QPushButton(bar);
    dismiss->setObjectName("closeViewer");
    dismiss->setAccessibleName("Close viewer");
    dismiss->setToolTip("Close viewer and disconnect");
    dismiss->setIcon(QIcon(":/viewer/icons/close.svg"));
    dismiss->setIconSize(QSize(16, 16));
    dismiss->setFixedWidth(28);
    row->addWidget(dismiss);
    connect(dismiss, &QPushButton::clicked, this, [this] {
        toggle->setChecked(false);
        close();
    });

    revealTimer = new QTimer(this);
    revealTimer->setSingleShot(true);
    revealTimer->setInterval(300);
    connect(revealTimer, &QTimer::timeout, this, [this] {
        revealed = true;
        updateBar();
    });
    for (auto *button : {toggle, expand, dismiss}) {
        button->setFixedHeight(24);
        button->setFocusPolicy(Qt::NoFocus);
        button->setCursor(Qt::PointingHandCursor);
    }
}

void Viewer::resizeEvent(QResizeEvent *event) {
    QWidget::resizeEvent(event);
    updateBar();
}

void Viewer::updateBar() {
    const bool captured = shortcuts.active();
    // Overlay the toolbar during fullscreen capture so revealing it never resizes the stream.
    const bool overlay = full && captured;
    if (!overlay) {
        revealTimer->stop();
        revealed = false;
    }
    layout()->setContentsMargins(0, overlay ? 0 : bar->height(), 0, 0);
    bar->setGeometry(0, 0, width(), bar->height());
    bar->setVisible(!overlay || revealed);
    const QString action = full ? "Exit full screen" : "Full screen";
    if (expand->accessibleName() != action) {
        expand->setIcon(QIcon(full ? ":/viewer/icons/collapse.svg" : ":/viewer/icons/expand.svg"));
        expand->setAccessibleName(action);
        expand->setToolTip(full ? action : action + "\nHover at the top-right edge to reveal controls");
    }

    const bool enabled = shortcuts.supported() && !stopped;
    toggle->setEnabled(enabled);
    const QString releaseKeys = "Release  Ctrl + Alt + Super + Esc";
    QString label = "Capture input";
    QString help = "Send desktop shortcuts to the remote machine";
    QString detail;
    if (!enabled) {
        label = stopped ? "Viewer stopped" : "Capture unavailable";
        help = stopped ? "Reconnect to the remote desktop" : "Wayland shortcut inhibition is unavailable";
    } else if (toggle->isChecked()) {
        label = captured ? "Capturing" : shortcuts.requested() ? "Waiting" : "Paused";
        detail = captured ? releaseKeys : shortcuts.requested() ? "Waiting for compositor"
                                                               : "Click the remote desktop";
        help = "Turn off keyboard capture";
    }
    if (toggle->text() != label) {
        toggle->setText(label);
        toggle->setStyleSheet(captured ? "QPushButton { background: #193833; color: #97ebce; }"
                                         "QPushButton:hover { background: #245048; }" : "");
    }
    toggle->setToolTip(enabled ? help + "\n" + releaseKeys : help);
    hint->setText(detail);
    hint->setVisible(width() >= 600 && !detail.isEmpty());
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
    if (full && shortcuts.active() && object == windowHandle()) {
        if (event->type() == QEvent::MouseMove) {
            auto *mouse = static_cast<QMouseEvent *>(event);
            const auto pos = mouse->position();
            if (revealed && pos.y() > bar->height() + 6 && !mouse->buttons()) {
                revealed = false;
                updateBar();
            } else if (!revealed && !mouse->buttons() && pos.x() >= width() - 96 && pos.y() < 5) {
                if (!revealTimer->isActive()) revealTimer->start();
            } else {
                revealTimer->stop();
            }
        } else if (event->type() == QEvent::MouseButtonPress || event->type() == QEvent::Leave) {
            revealTimer->stop();
        }
    }
    if (object == host && event->type() == QEvent::Resize) {
        // The full address stays in the window title and the hostname tooltip.
        const auto name = peer.host().endsWith(".ts.net") ? peer.host().section('.', 0, 0) : peer.host();
        host->setText(host->fontMetrics().elidedText(name, Qt::ElideRight, host->width()));
    }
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
