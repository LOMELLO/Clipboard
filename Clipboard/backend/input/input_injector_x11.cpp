#include "input_injector.h"

#include <QCoreApplication>
#include <QHash>
#include <QList>
#include <QThread>
#include <QVariantMap>

// X11 headers define macros (None, Bool, Status, KeyPress...) that clash with Qt: include them last.
#include <X11/XKBlib.h>
#include <X11/Xlib.h>
#include <X11/extensions/XTest.h>
#include <X11/keysym.h>
#include <xkbcommon/xkbcommon.h>

namespace {
struct Key {
    KeyCode code = 0;
    bool shift = false;
};

KeySym specialKeysym(const QString &name) {
    static const QHash<QString, KeySym> keys{
        {QStringLiteral("backspace"), XK_BackSpace},
        {QStringLiteral("delete"), XK_Delete},
        {QStringLiteral("enter"), XK_Return},
        {QStringLiteral("tab"), XK_Tab},
        {QStringLiteral("escape"), XK_Escape},
        {QStringLiteral("left"), XK_Left},
        {QStringLiteral("right"), XK_Right},
        {QStringLiteral("up"), XK_Up},
        {QStringLiteral("down"), XK_Down},
        {QStringLiteral("home"), XK_Home},
        {QStringLiteral("end"), XK_End},
    };
    return keys.value(name, NoSymbol);
}

// Whether Shift alone selects the second level of the key (true for letters, digits, symbols).
bool shiftGivesLevel2(XkbDescPtr xkb, int keycode, int group) {
    const XkbKeyTypePtr type = XkbKeyKeyType(xkb, keycode, group);
    for (int i = 0; i < type->map_count; ++i) {
        const XkbKTMapEntryRec &entry = type->map[i];
        if (entry.active && entry.level == 1 && entry.mods.mask == ShiftMask) return true;
    }
    return false;
}

Display *openDisplay() {
    Display *display = XOpenDisplay(nullptr);
    if (!display) return nullptr;
    int event = 0, error = 0, major = 0, minor = 0;
    if (!XTestQueryExtension(display, &event, &error, &major, &minor)) {
        XCloseDisplay(display);
        return nullptr;
    }
    return display;
}
}

struct InputInjector::Private {
    Display *display = nullptr;
    // Keycodes without symbols that were given a character to type it, least recently used first
    QList<KeyCode> scratch;
    QHash<KeyCode, char32_t> scratchChars;

    ~Private() {
        if (!display) return;
        for (KeyCode code : std::as_const(scratch)) {
            KeySym none[2] = {NoSymbol, NoSymbol};
            XChangeKeyboardMapping(display, code, 2, none, 1);
        }
        XSync(display, False);
        XCloseDisplay(display);
    }
};

InputInjector::InputInjector() : d(std::make_unique<Private>()) {}
InputInjector::~InputInjector() = default;

bool InputInjector::isSupported() {
    static const bool supported = [] {
        Display *display = openDisplay();
        if (display) XCloseDisplay(display);
        return display != nullptr;
    }();
    return supported;
}

QString InputInjector::status() {
    if (!isSupported())
        return QCoreApplication::translate("InputInjector",
            "Typing from the phone needs an X11 session with the XTEST extension.");
    if (qEnvironmentVariable("XDG_SESSION_TYPE") == QLatin1String("wayland"))
        return QCoreApplication::translate("InputInjector",
            "Your session uses Wayland: text is typed only into apps that run through XWayland.");
    return QCoreApplication::translate("InputInjector", "Text is typed where the cursor is on this computer.");
}

bool InputInjector::apply(const QVariantList &ops) {
    if (!d->display) d->display = openDisplay();
    Display *display = d->display;
    if (!display) return false;

    // The current keyboard layout, fetched every time: the user may switch layouts.
    XkbDescPtr xkb = XkbGetMap(display, XkbAllClientInfoMask, XkbUseCoreKbd);
    if (!xkb) return false;
    XkbStateRec state{};
    XkbGetState(display, XkbUseCoreKbd, &state);

    // Forget our assignments that a new layout has replaced.
    for (qsizetype i = d->scratch.size() - 1; i >= 0; --i) {
        const KeyCode code = d->scratch.at(i);
        const KeySym current = XkbKeyNumGroups(xkb, code) > 0 ? XkbKeySymEntry(xkb, code, 0, 0) : NoSymbol;
        if (xkb_keysym_to_utf32(xkb_keysym_t(current)) != d->scratchChars.value(code)) {
            d->scratchChars.remove(code);
            d->scratch.removeAt(i);
        }
    }

    // Characters reachable in the active layout without modifiers or with Shift
    QHash<char32_t, Key> available;
    QList<KeyCode> unused;
    for (int code = xkb->min_key_code; code <= xkb->max_key_code; ++code) {
        const int groups = XkbKeyNumGroups(xkb, code);
        if (groups == 0) {
            if (code >= 8 && !d->scratchChars.contains(KeyCode(code))) unused.append(KeyCode(code));
            continue;
        }
        const int group = state.group < groups ? state.group : 0;
        const int width = XkbKeyGroupWidth(xkb, code, group);
        for (int level = 0; level < qMin(width, 2); ++level) {
            if (level == 1 && !shiftGivesLevel2(xkb, code, group)) break;
            const KeySym keysym = XkbKeySymEntry(xkb, code, level, group);
            // Keypad keys type differently in terminals and some apps
            if (keysym >= XK_KP_Space && keysym <= XK_KP_Equal) continue;
            const char32_t character = xkb_keysym_to_utf32(xkb_keysym_t(keysym));
            const auto existing = available.constFind(character);
            if (character != 0 && (existing == available.constEnd() || (existing->shift && level == 0)))
                available.insert(character, {KeyCode(code), level == 1});
        }
    }
    XkbFreeKeyboard(xkb, 0, True);

    // A character outside the layout is assigned to a keycode without symbols, as xdotool does.
    const auto keyFor = [&](char32_t character, Key *key) -> bool {
        const auto it = available.constFind(character);
        if (it != available.constEnd()) {
            *key = it.value();
            if (d->scratch.removeOne(key->code)) d->scratch.append(key->code);
            return true;
        }
        const KeySym keysym = KeySym(xkb_utf32_to_keysym(uint32_t(character)));
        if (keysym == NoSymbol) return false;

        KeyCode code = 0;
        bool reused = false;
        if (!unused.isEmpty()) {
            code = unused.takeFirst();
        } else if (!d->scratch.isEmpty()) {
            code = d->scratch.takeFirst();
            available.remove(d->scratchChars.value(code));
            reused = true;
        }
        if (!code) return false;
        if (reused) {
            // Let the focused app read the earlier character before the keycode changes meaning.
            XSync(display, False);
            QThread::msleep(20);
        }
        KeySym symbols[2] = {keysym, keysym};
        XChangeKeyboardMapping(display, code, 2, symbols, 1);
        XSync(display, False);
        d->scratch.append(code);
        d->scratchChars.insert(code, character);
        *key = {code, false};
        available.insert(character, *key);
        return true;
    };

    const KeyCode shiftCode = XKeysymToKeycode(display, XK_Shift_L);
    bool typed = false;
    const auto tap = [&](Key key) {
        const bool shift = key.shift && shiftCode;
        if (shift) XTestFakeKeyEvent(display, shiftCode, True, CurrentTime);
        XTestFakeKeyEvent(display, key.code, True, CurrentTime);
        XTestFakeKeyEvent(display, key.code, False, CurrentTime);
        if (shift) XTestFakeKeyEvent(display, shiftCode, False, CurrentTime);
        typed = true;
    };
    const auto tapSpecial = [&](KeySym keysym) {
        const KeyCode code = XKeysymToKeycode(display, keysym);
        if (code) tap({code, false});
    };

    for (const QVariant &value : ops) {
        const QVariantMap op = value.toMap();
        if (op.value("k").toString() == QLatin1String("text")) {
            QString text = op.value("t").toString();
            text.replace(QLatin1String("\r\n"), QLatin1String("\n"));
            text.replace(u'\r', u'\n');
            for (const char32_t character : text.toUcs4()) {
                Key key;
                if (character == '\n') tapSpecial(XK_Return);
                else if (character == '\t') tapSpecial(XK_Tab);
                else if (character < 0x20 || (character >= 0x7f && character < 0xa0)) continue;
                else if (keyFor(character, &key)) tap(key);
            }
        } else {
            const KeySym keysym = specialKeysym(op.value("n").toString());
            if (keysym == NoSymbol) continue;
            const int count = op.value("c").toInt();
            for (int i = 0; i < count; ++i) tapSpecial(keysym);
        }
    }
    XSync(display, False);
    return typed;
}
