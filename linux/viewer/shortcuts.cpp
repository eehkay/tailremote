#include "shortcuts.h"
#include "inhibit.h"
#include <QGuiApplication>
#include <QWindow>
#include <QtGui/qguiapplication_platform.h>
#include <qpa/qplatformwindow_p.h>
#include <cstring>

using QNativeInterface::QWaylandApplication;
using QNativeInterface::Private::QWaylandWindow;

Shortcuts::Shortcuts() {
    auto *wayland = qGuiApp->nativeInterface<QWaylandApplication>();
    if (!wayland) return;
    auto *registry = wl_display_get_registry(wayland->display());
    static const wl_registry_listener listener = {
        [](void *data, wl_registry *reg, uint32_t id, const char *name, uint32_t) {
            auto *self = static_cast<Shortcuts *>(data);
            const auto *iface = &zwp_keyboard_shortcuts_inhibit_manager_v1_interface;
            if (!self->manager && !std::strcmp(name, iface->name))
                self->manager = static_cast<zwp_keyboard_shortcuts_inhibit_manager_v1 *>(
                    wl_registry_bind(reg, id, iface, 1));
        },
        [](void *, wl_registry *, uint32_t) {}};
    wl_registry_add_listener(registry, &listener, this);
    wl_display_roundtrip(wayland->display());
    wl_registry_destroy(registry);
}

Shortcuts::~Shortcuts() {
    release();
    if (manager) zwp_keyboard_shortcuts_inhibit_manager_v1_destroy(manager);
}

void Shortcuts::request(QWindow *window) {
    if (!manager || inhibitor || !window || !window->isActive()) return;
    auto *native = window->nativeInterface<QWaylandWindow>();
    auto *seat = qGuiApp->nativeInterface<QWaylandApplication>()->seat();
    if (!native || !native->surface() || !seat) return;

    static const zwp_keyboard_shortcuts_inhibitor_v1_listener listener = {
        [](void *data, auto *) { static_cast<Shortcuts *>(data)->granted = true; },
        [](void *data, auto *) { static_cast<Shortcuts *>(data)->granted = false; }};
    inhibitor =
        zwp_keyboard_shortcuts_inhibit_manager_v1_inhibit_shortcuts(manager, native->surface(), seat);
    zwp_keyboard_shortcuts_inhibitor_v1_add_listener(inhibitor, &listener, this);
}

void Shortcuts::release() {
    if (inhibitor) zwp_keyboard_shortcuts_inhibitor_v1_destroy(inhibitor);
    inhibitor = nullptr;
    granted = false;
}
