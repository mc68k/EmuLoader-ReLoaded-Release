#include "BringToFront.h"

#include <QGuiApplication>
#include <QWidget>

#if defined(Q_OS_UNIX) && !defined(Q_OS_MACOS) && QT_CONFIG(xcb)
#include <QLibrary>
#include <cstdint>
#include <cstdlib>
#define EL_X11 1
#endif

namespace eld {

#ifdef EL_X11
namespace {
// Desktops such as GNOME (Ubuntu) leave a window in the task bar and only say "... is ready" when it
// asks for the focus with a time older than the last key pressed in another window. Qt asks with the
// time of the last thing it heard of, which is before the key that ended the game. So the window
// manager is asked as a task bar would, for the user (EWMH _NET_ACTIVE_WINDOW, source 2), with no
// time. (libxcb is there already, as Qt draws with it; loaded by name, there's nothing to link.)
struct Cookie { unsigned int sequence; };
struct Reply { uint8_t type, detail; uint16_t sequence; uint32_t length, value; }; // (value: the atom, or the root window)
struct ClientMessage { uint8_t type, format; uint16_t sequence; uint32_t window, message, data[5]; };
static_assert(sizeof(ClientMessage) == 32, "an X event is 32 bytes");

void askWindowManager(quint32 window) {
    auto* x11 = qGuiApp ? qGuiApp->nativeInterface<QNativeInterface::QX11Application>() : nullptr;
    xcb_connection_t* c = x11 ? x11->connection() : nullptr;
    if (!c) return; // (Wayland, or drawn off screen)
    QLibrary xcb("xcb", 1);
    const auto internAtom = reinterpret_cast<Cookie (*)(xcb_connection_t*, uint8_t, uint16_t, const char*)>(xcb.resolve("xcb_intern_atom"));
    const auto internAtomReply = reinterpret_cast<Reply* (*)(xcb_connection_t*, Cookie, void**)>(xcb.resolve("xcb_intern_atom_reply"));
    const auto geometry = reinterpret_cast<Cookie (*)(xcb_connection_t*, uint32_t)>(xcb.resolve("xcb_get_geometry"));
    const auto geometryReply = reinterpret_cast<Reply* (*)(xcb_connection_t*, Cookie, void**)>(xcb.resolve("xcb_get_geometry_reply"));
    const auto sendEvent = reinterpret_cast<Cookie (*)(xcb_connection_t*, uint8_t, uint32_t, uint32_t, const char*)>(xcb.resolve("xcb_send_event"));
    const auto flush = reinterpret_cast<int (*)(xcb_connection_t*)>(xcb.resolve("xcb_flush"));
    if (!internAtom || !internAtomReply || !geometry || !geometryReply || !sendEvent || !flush) return;
    static const char name[] = "_NET_ACTIVE_WINDOW";
    Reply* atom = internAtomReply(c, internAtom(c, 0, sizeof(name) - 1, name), nullptr);
    Reply* place = geometryReply(c, geometry(c, window), nullptr);
    if (atom && place) {
        constexpr uint8_t kClientMessage = 33;
        constexpr uint32_t kToWindowManager = 0x00180000; // SubstructureNotify | SubstructureRedirect
        const ClientMessage m{kClientMessage, 32, 0, window, atom->value, {2, 0, 0, 0, 0}};
        sendEvent(c, 0, place->value, kToWindowManager, reinterpret_cast<const char*>(&m));
        flush(c);
    }
    std::free(atom);
    std::free(place);
}
} // namespace
#endif

void bringToFront(QWidget* window) {
    if (!window) return;
    window->show();
    window->raise();
    window->activateWindow();
#ifdef EL_X11
    askWindowManager(quint32(window->winId()));
#endif
}

} // namespace eld
