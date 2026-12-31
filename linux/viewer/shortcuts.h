#pragma once

class QWindow;
struct zwp_keyboard_shortcuts_inhibit_manager_v1;
struct zwp_keyboard_shortcuts_inhibitor_v1;

// The compositor owns activation. A request alone never means that keys are captured.
class Shortcuts {
  public:
    Shortcuts();
    ~Shortcuts();
    Shortcuts(const Shortcuts &) = delete;
    Shortcuts &operator=(const Shortcuts &) = delete;

    bool supported() const { return manager != nullptr; }
    bool requested() const { return inhibitor != nullptr; }
    bool active() const { return granted; }
    void request(QWindow *window);
    void release();

  private:
    zwp_keyboard_shortcuts_inhibit_manager_v1 *manager = nullptr;
    zwp_keyboard_shortcuts_inhibitor_v1 *inhibitor = nullptr;
    bool granted = false;
};
