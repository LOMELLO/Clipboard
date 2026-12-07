#include "input_injector.h"

#include <QCoreApplication>
#include <QHash>
#include <QVariantMap>
#include <vector>

#include <windows.h>

struct InputInjector::Private {};

namespace {
struct KeyCode {
    WORD vk = 0;
    bool extended = false;
};

bool keyCode(const QString &name, KeyCode *code) {
    static const QHash<QString, KeyCode> keys{
        {QStringLiteral("backspace"), {VK_BACK, false}},
        {QStringLiteral("delete"), {VK_DELETE, true}},
        {QStringLiteral("enter"), {VK_RETURN, false}},
        {QStringLiteral("tab"), {VK_TAB, false}},
        {QStringLiteral("escape"), {VK_ESCAPE, false}},
        {QStringLiteral("left"), {VK_LEFT, true}},
        {QStringLiteral("right"), {VK_RIGHT, true}},
        {QStringLiteral("up"), {VK_UP, true}},
        {QStringLiteral("down"), {VK_DOWN, true}},
        {QStringLiteral("home"), {VK_HOME, true}},
        {QStringLiteral("end"), {VK_END, true}},
    };
    const auto it = keys.constFind(name);
    if (it == keys.constEnd()) return false;
    *code = it.value();
    return true;
}

void addKey(std::vector<INPUT> &inputs, KeyCode code) {
    INPUT input{};
    input.type = INPUT_KEYBOARD;
    input.ki.wVk = code.vk;
    input.ki.wScan = WORD(MapVirtualKeyW(code.vk, MAPVK_VK_TO_VSC));
    input.ki.dwFlags = code.extended ? KEYEVENTF_EXTENDEDKEY : 0;
    inputs.push_back(input);
    input.ki.dwFlags |= KEYEVENTF_KEYUP;
    inputs.push_back(input);
}

// KEYEVENTF_UNICODE types the character itself, whatever the keyboard layout of this
// computer is. Characters outside the BMP are sent as their two surrogates.
void addUnit(std::vector<INPUT> &inputs, char16_t unit) {
    INPUT input{};
    input.type = INPUT_KEYBOARD;
    input.ki.wScan = unit;
    input.ki.dwFlags = KEYEVENTF_UNICODE;
    inputs.push_back(input);
    input.ki.dwFlags |= KEYEVENTF_KEYUP;
    inputs.push_back(input);
}
}

InputInjector::InputInjector() : d(std::make_unique<Private>()) {}
InputInjector::~InputInjector() = default;

bool InputInjector::isSupported() {
    return true;
}

QString InputInjector::status() {
    return QCoreApplication::translate("InputInjector",
        "Text is typed where the cursor is on this computer. Windows does not allow typing "
        "into apps that run as administrator.");
}

bool InputInjector::apply(const QVariantList &ops) {
    std::vector<INPUT> inputs;
    for (const QVariant &value : ops) {
        const QVariantMap op = value.toMap();
        if (op.value("k").toString() == QLatin1String("text")) {
            const QString text = op.value("t").toString();
            for (qsizetype i = 0; i < text.size(); ++i) {
                const QChar c = text.at(i);
                if (c == u'\r') {
                    if (i + 1 < text.size() && text.at(i + 1) == u'\n') continue;
                    addKey(inputs, {VK_RETURN, false});
                } else if (c == u'\n') {
                    addKey(inputs, {VK_RETURN, false});
                } else if (c == u'\t') {
                    addKey(inputs, {VK_TAB, false});
                } else if (c.category() != QChar::Other_Control) {
                    addUnit(inputs, c.unicode());
                }
            }
        } else {
            KeyCode code;
            if (!keyCode(op.value("n").toString(), &code)) continue;
            const int count = op.value("c").toInt();
            for (int i = 0; i < count; ++i) addKey(inputs, code);
        }
    }
    if (inputs.empty()) return false;

    // Long input is sent in parts, so the focused app keeps up with it.
    constexpr size_t chunk = 128;
    bool ok = true;
    for (size_t offset = 0; offset < inputs.size(); offset += chunk) {
        if (offset > 0) Sleep(1);
        const UINT count = UINT(qMin(chunk, inputs.size() - offset));
        // Fails without an error code when the focused app runs with higher privileges.
        if (SendInput(count, inputs.data() + offset, sizeof(INPUT)) != count) ok = false;
    }
    return ok;
}
