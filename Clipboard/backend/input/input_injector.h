#pragma once

#include <QString>
#include <QVariantList>
#include <memory>

// Types remote keyboard input (see remote_input.h) into the focused window of this computer.
// Windows: SendInput. Linux: XTest on X11. Other systems: not supported.
class InputInjector {
public:
    InputInjector();
    ~InputInjector();
    InputInjector(const InputInjector &) = delete;
    InputInjector &operator=(const InputInjector &) = delete;

    // ops must pass RemoteInput::validate(). Returns false when nothing could be typed.
    bool apply(const QVariantList &ops);

    static bool isSupported();
    // Explanation for the settings page: how typing works here and its limits.
    static QString status();

private:
    struct Private;
    std::unique_ptr<Private> d;
};
