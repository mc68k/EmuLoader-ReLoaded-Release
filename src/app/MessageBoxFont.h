// MessageBoxFont - message boxes on macOS with the program's own weights.
//
// Qt gives macOS's message boxes a bold font, for a short heading; here the whole message is often
// in it, with its own <b> for what matters. So: the explanation (informative text) in the usual
// weight, and the message too, unless it's a plain heading over an explanation. And a message
// without formatting would be shown by macOS itself, all in bold and without Night Mode's colors:
// EmuLoader ReLoaded's own window is used for all of them.
#pragma once

namespace eld {

void installMessageBoxFont(); // once, for every message box of the application

} // namespace eld
