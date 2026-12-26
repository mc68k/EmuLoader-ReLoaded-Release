// The window restored from the task bar, in front of the others and with the focus: after a game, or
// when EmuLoader is started again while it runs.
#pragma once

class QWidget;

namespace eld {

void bringToFront(QWidget* window);

} // namespace eld
