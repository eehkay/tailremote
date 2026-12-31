#include "viewer.h"
#include <cstdio>
#include <optional>
#include <memory>
#include <QApplication>
#include <QLabel>
#include <QLayout>
#include <QPushButton>
#include <QTest>
#include <QWebEngineSettings>
#include <QWebEngineView>
#include <QWindow>

#define CHECK(condition)                                                                               \
    do {                                                                                               \
        if (!(condition)) {                                                                            \
            fprintf(stderr, "Line %d failed: %s\n", __LINE__, #condition);                             \
            return 1;                                                                                  \
        }                                                                                              \
    } while (0)

static bool evaluate(QWebEnginePage *page, const QString &script) {
    auto result = std::make_shared<std::optional<bool>>();
    page->runJavaScript(script, [result](const QVariant &value) { *result = value.toBool(); });
    return QTest::qWaitFor([result] { return result->has_value(); }, 2500) && **result;
}

int main(int argc, char **argv) {
    const QUrl peer("https://workstation.example.ts.net:7443");
    CHECK(validPeer(peer));
    CHECK(!validPeer(QUrl("http://workstation.example.ts.net:7443")));
    CHECK(!validPeer(QUrl("https://user@workstation.example.ts.net")));
    CHECK(!validPeer(QUrl("file:///etc/hosts")));
    CHECK(!samePeer(peer, QUrl("https://workstation.example.ts.net:7444/")));
    CHECK(!samePeer(peer, QUrl("https://other.example.test:7443/")));
    CHECK(samePeer(peer, peer.resolved(QUrl("/app.js"))));
    if (argc < 2 || QString(argv[1]) != "--wayland") return 0;

    QApplication app(argc, argv);
    Viewer viewer(peer);
    viewer.resize(840, 480);
    viewer.show();
    auto *web = viewer.findChild<QWebEngineView *>();
    auto *toggle = viewer.findChild<QPushButton *>("capture");
    auto *expand = viewer.findChild<QPushButton *>("fullscreen");
    auto *dismiss = viewer.findChild<QPushButton *>("closeViewer");
    CHECK(toggle && expand && web && dismiss);
    auto *bar = viewer.findChild<QWidget *>("viewerBar");
    auto *host = viewer.findChild<QLabel *>("host");
    auto *hint = viewer.findChild<QLabel *>("hint");
    CHECK(bar && host && hint);
    auto status = [toggle](const QString &text) { return toggle->text() == text; };
    auto preview = [&](const QString &name) {
        bar->layout()->activate();
        const auto path = qEnvironmentVariable("VIEWER_TEST_PREVIEW");
        if (!path.isEmpty()) bar->grab().save(path + "/" + name + ".png");
    };
    CHECK(QTest::qWaitForWindowActive(&viewer, 3000));
    CHECK(toggle->isEnabled() && !toggle->isChecked());
    CHECK(bar->height() == 32 && !hint->isVisible());
    CHECK(dismiss->isVisible() && dismiss->focusPolicy() == Qt::NoFocus);
    CHECK(!dismiss->icon().isNull() && dismiss->accessibleName() == "Close viewer");
    CHECK(dismiss->x() > expand->x() && dismiss->geometry().right() < bar->width());
    CHECK(host->text() == "workstation" && host->toolTip() == peer.authority());
    CHECK(!toggle->icon().isNull() && !expand->icon().isNull());
    CHECK(expand->accessibleName() == "Full screen" && status("Capture input"));
    CHECK(toggle->toolTip().contains("Ctrl + Alt + Super + Esc"));
    preview("idle");
    // Swap in an offline document rather than navigating to a real host.
    auto *page = new QWebEnginePage(web);
    web->setPage(page);
    page->settings()->setAttribute(QWebEngineSettings::PlaybackRequiresUserGesture, false);
    page->setHtml(R"HTML(
        <body style="background:#222;color:white;font:20px sans-serif">
        <p>TailRemote · Local input test</p>
        <div id="stage" tabindex="0"><video id="screen" autoplay muted></video></div>
        <div id="connection" hidden></div><input><dialog>Test</dialog>
        <script>
        const canvas = document.createElement('canvas');
        const video = document.querySelector('video');
        video.srcObject = canvas.captureStream(10);
        setInterval(() => canvas.getContext('2d').fillRect(0, 0, 100, 100), 80);
        let released = false, workspace = false;
        window.addEventListener('blur', () => released = true);
        stage.addEventListener('keydown', e => {
            if (e.metaKey && e.code === 'Digit1') workspace = true;
        });
        </script>
    )HTML",
                  peer);
    web->setFocus();
    CHECK(QTest::qWaitFor([&] { return evaluate(page, "video.videoWidth > 0"); }, 4000));
    CHECK(evaluate(
        page, "RTCRtpReceiver.getCapabilities('video').codecs.some(c => c.mimeType === 'video/H264')"));
    CHECK(evaluate(page, "stage.focus(); document.activeElement === stage"));
    toggle->click();
    CHECK(QTest::qWaitFor([&] { return status("Capturing"); }, 2500));
    CHECK(hint->isVisible() == (viewer.width() >= 600));
    CHECK(hint->text().contains("Ctrl + Alt + Super + Esc"));
    preview("capturing");
    CHECK(!hint->isVisible() || hint->width() >= hint->sizeHint().width());
    CHECK(toggle->width() >= toggle->sizeHint().width());
    auto *focus = QApplication::focusWidget();
    CHECK(focus);
    QKeyEvent down(QEvent::KeyPress, Qt::Key_1, Qt::MetaModifier, 10, '1', 64, "1");
    QKeyEvent up(QEvent::KeyRelease, Qt::Key_1, Qt::MetaModifier, 10, '1', 64, "1");
    QApplication::sendEvent(focus, &down);
    QApplication::sendEvent(focus, &up);
    CHECK(QTest::qWaitFor([&] { return evaluate(page, "workspace"); }, 1200));
    CHECK(evaluate(page, "document.querySelector('input').focus(); true"));
    CHECK(QTest::qWaitFor([&] { return status("Paused"); }, 1200));
    preview("paused");
    CHECK(evaluate(page, "released"));
    CHECK(evaluate(page, "stage.focus(); true"));
    CHECK(QTest::qWaitFor([&] { return status("Capturing"); }, 1200));
    CHECK(evaluate(page, "video.pause(); true"));
    CHECK(QTest::qWaitFor([&] { return status("Paused"); }, 1200));
    CHECK(evaluate(page, "video.play(); true"));
    CHECK(QTest::qWaitFor([&] { return status("Capturing"); }, 1200));
    CHECK(evaluate(page, "document.querySelector('dialog').showModal(); true"));
    CHECK(QTest::qWaitFor([&] { return status("Paused"); }, 1200));
    CHECK(evaluate(page, "document.querySelector('dialog').close(); stage.focus(); true"));
    CHECK(QTest::qWaitFor([&] { return status("Capturing"); }, 1200));
    expand->click();
    CHECK(QTest::qWaitFor([&] { return viewer.isFullScreen() && !toggle->isVisible(); }, 1500));
    const auto edge = [&] { return QPoint(viewer.width() - 15, 1); };
    CHECK(QTest::qWaitFor([&] { return web->height() == viewer.height(); }, 1200));
    QTest::mouseMove(viewer.windowHandle(), edge());
    CHECK(QTest::qWaitFor([&] { return dismiss->isVisible(); }, 1200));
    CHECK(status("Capturing") && web->height() == viewer.height());
    QTest::mouseMove(viewer.windowHandle(), QPoint(120, 120));
    CHECK(QTest::qWaitFor([&] { return !dismiss->isVisible(); }, 1200));
    QTest::keyClick(QApplication::focusWidget(), Qt::Key_Escape,
                    Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier);
    CHECK(!toggle->isChecked() && status("Capture input"));
    CHECK(toggle->isVisible() && expand->accessibleName() == "Exit full screen");
    expand->click();
    CHECK(QTest::qWaitFor([&] { return !viewer.isFullScreen(); }, 1200));
    toggle->click();
    CHECK(QTest::qWaitFor([&] { return status("Capturing"); }, 1200));
    if (app.arguments().contains("--fullscreen-close")) {
        expand->click();
        CHECK(QTest::qWaitFor([&] { return viewer.isFullScreen() && !bar->isVisible(); }, 1200));
        QTest::mouseMove(viewer.windowHandle(), edge());
        CHECK(QTest::qWaitFor([&] { return dismiss->isVisible(); }, 1200));
    }
    CHECK(dismiss->isVisible() && status("Capturing"));
    const auto closeAt = dismiss->mapTo(&viewer, dismiss->rect().center());
    QTest::mouseMove(viewer.windowHandle(), closeAt);
    CHECK(QTest::qWaitFor([&] { return dismiss->underMouse(); }, 800));
    preview("close");
    QTest::mouseClick(viewer.windowHandle(), Qt::LeftButton, Qt::NoModifier, closeAt);
    CHECK(!viewer.isVisible() && !toggle->isChecked() && status("Capture input"));
    puts("Wayland capture, H.264, Super+1, pause, fullscreen, emergency release and close passed");
    return 0;
}
