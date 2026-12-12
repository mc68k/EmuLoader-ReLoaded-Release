// GameFontsDialog - port of TFormGamesListFontSettings (uGamesListFontSettings.pas).
// Lists the five kinds of sets, each drawn in its own font and color, with the color beside it.
// Buttons under the list change the selected kind's font or color (or set its default font);
// double-click changes the font, or the color when on the Color column; right-click has the
// same, and Set All to Default Fonts.
#pragma once

#include "GameFonts.h"

#include <QDialog>
#include <memory>

namespace Ui { class FormGamesListFontSettings; }
class QStandardItemModel;

namespace eld {

class GameFontsDialog : public QDialog {
    Q_OBJECT
public:
    GameFontsDialog(const GameFonts& fonts, QWidget* parent = nullptr);
    ~GameFontsDialog() override;
    const GameFonts& fonts() const { return fonts_; }

private:
    void refresh();
    void changeFont(int row);
    void changeColor(int row);
    int selectedRow() const;
    std::unique_ptr<Ui::FormGamesListFontSettings> ui_;
    GameFonts fonts_;
    QStandardItemModel* model_ = nullptr;
};

} // namespace eld
