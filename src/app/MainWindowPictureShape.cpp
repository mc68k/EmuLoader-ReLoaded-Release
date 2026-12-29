// The proportions of the games' screen pictures (PictureShape): Correct Picture Proportions for
// every game (picture menu, Menu Options > Images, Settings > Pictures), and one game's own.
#include "MainWindow.h"
#include "DiagnosticLog.h"
#include "FileProblem.h"
#include "GamesIconView.h"
#include "ImageView.h"

#include <QDir>
#include <QMenu>
#include <utility>

namespace eld {

namespace {
struct ShapeItem { const char* name; PictureShape::Choice choice; };
const ShapeItem kItems[] = {{"PopupImageShapeAuto", PictureShape::Automatic}, {"PopupImageShape43", PictureShape::FourThree},
                            {"PopupImageShape169", PictureShape::SixteenNine}, {"PopupImageShapeStored", PictureShape::AsStored}};
}

QString MainWindow::pictureChoicesFile() const { return fe_.iniFilesFolder() + "picture_proportions.ini"; }

PictureShape MainWindow::pictureShape(const MameGame& g) const {
    PictureShape::Choice choice = pictureChoices_.of(g);
    if (choice == PictureShape::Automatic && !correctPictures_) choice = PictureShape::AsStored;
    if (choice != PictureShape::Automatic) return PictureShape::of(g, choice);
    // a software list says nothing of the screen: a Game Boy's isn't a TV, and its machines know
    const QVector<MameGame>& games = db_.games();
    if (softwareScreensOf_ != games.constData()) {
        softwareScreensOf_ = games.constData();
        softwareScreens_.clear();
        listTurned_ = PictureShape::listTurned(games);
        QHash<QString, std::pair<int, int>> count; // LCDs, others
        for (const MameGame& m : games) {
            if (m.isSoftware() || m.screenType < 0) continue;
            for (const QString& list : m.softwareLists) ++(m.screenType >= 2 ? count[list].first : count[list].second);
        }
        for (auto it = count.cbegin(); it != count.cend(); ++it)
            if (it->first > it->second) softwareScreens_.insert(it.key(), 2);
    }
    PictureShape s = PictureShape::of(g, choice, listTurned_);
    if (g.isSoftware()) s.screenType = softwareScreens_.value(g.softwareList, s.screenType);
    return s;
}

void MainWindow::setupPictureShapes() {
    correctPictures_ = fe_.ini().readBool("Images", "CorrectProportions", true);
    pictureChoicesRead_ = pictureChoices_.load(pictureChoicesFile());
    if (QAction* a = menus_.action("PopupImagesCorrectProportions")) {
        a->setCheckable(true);
        a->setChecked(correctPictures_);
        menus_.on("PopupImagesCorrectProportions", [this, a] { setCorrectPictures(a->isChecked()); });
    }
    for (const ShapeItem& i : kItems) menus_.on(i.name, [this, c = i.choice] { setGameShape(c); });
    // the selected game's, as the menu opens; not for a flyer or a cabinet
    if (QMenu* m = menus_.menu("PopupMenuImages"))
        connect(m, &QMenu::aboutToShow, this, [this] {
            const MameGame* g = currentGame();
            const bool on = g && (!popupView_ || PictureShape::isScreen(popupView_->property("imageCategory").toInt()));
            const PictureShape::Choice now = g ? pictureChoices_.of(*g) : PictureShape::Automatic;
            for (const ShapeItem& i : kItems)
                if (QAction* a = menus_.action(i.name)) {
                    a->setEnabled(on);
                    a->setChecked(i.choice == now);
                }
        });
}

void MainWindow::picturesChangedShape() {
    updateImage();
    if (iconView_) iconView_->reloadThumbnails(false);
}

void MainWindow::setCorrectPictures(bool on) {
    if (on == correctPictures_) return;
    correctPictures_ = on;
    fe_.ini().writeInteger("Images", "CorrectProportions", on ? 1 : 0);
    if (QAction* a = menus_.action("PopupImagesCorrectProportions")) a->setChecked(on); // (from Settings)
    picturesChangedShape();
}

void MainWindow::setGameShape(PictureShape::Choice c) {
    const MameGame* g = currentGame();
    if (!g) return;
    const QString file = pictureChoicesFile();
    // another program had it open as EmuLoader started: read it again, rather than write over it
    if (!pictureChoicesRead_ && !(pictureChoicesRead_ = pictureChoices_.load(file))) {
        FileProblem::cantSave(this, tr("Picture Proportions"), file);
        return;
    }
    PictureChoices changed = pictureChoices_;
    changed.set(*g, c);
    if (!changed.save(file)) {
        FileProblem::cantSave(this, tr("Picture Proportions"), file);
        return;
    }
    pictureChoices_ = changed;
    DiagnosticLog::write("pictures", "Proportions chosen for " + g->key());
    picturesChangedShape();
}

} // namespace eld
