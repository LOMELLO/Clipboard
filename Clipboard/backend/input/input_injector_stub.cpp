#include "input_injector.h"

#include <QCoreApplication>

// Systems where typing remote input is not implemented (Android, macOS, Linux without XTest).
struct InputInjector::Private {};

InputInjector::InputInjector() : d(std::make_unique<Private>()) {}
InputInjector::~InputInjector() = default;

bool InputInjector::isSupported() {
    return false;
}

QString InputInjector::status() {
    return QCoreApplication::translate("InputInjector",
        "Typing from the phone is not supported on this system yet.");
}

bool InputInjector::apply(const QVariantList &ops) {
    Q_UNUSED(ops);
    return false;
}
