module mainwindow;

import std;
import Qt;
import workoutlib;
import workoutmodel;
import workoutcommon;
import workoutview;
import color;
import settings;
import qobjectptr;

using namespace Qt::StringLiterals;
using namespace QColorConstants;
using namespace Colors;

/**
 * @brief Maps a 0-based zone row to its power zone.
 *
 * @param zoneIndex The 0-based zone row index.
 * @return The corresponding 1-based Workouts::PWZ enumerator (row 0 is P1);
 *         rows are 0-based, PWZ values are 1-based.
 */
Workouts::PWZ MainWindowUI::zoneOfIndex (qsizetype zoneIndex)
{ return static_cast<Workouts::PWZ> (zoneIndex + 1); }

/**
 * @brief Opens the color chooser for a zone and applies a valid choice.
 *
 * @param zoneIndex The 0-based zone row whose color is chosen.
 * @post A valid choice is applied and persisted via applyZoneColor;
 *       cancelling leaves the color untouched.
 */
void MainWindowUI::onZoneColorClicked (qsizetype zoneIndex)
{
  const auto chosen = QColorDialog::getColor (
      m_zoneColors.getZoneColor (zoneOfIndex (zoneIndex)), this,
      tr ("Select zone color"));
  if (chosen.isValid ())
    {
      applyZoneColor (zoneIndex, chosen);
    }
}

/**
 * @brief Applies a zone color and refreshes everything that shows it.
 *
 * @param zoneIndex The 0-based zone row; indices outside the zone button
 *        list are ignored.
 * @param color The color to apply.
 * @post The color is persisted in m_zoneColors, the zone's button is
 *       restyled, the tree and chart are refreshed (they resolve their
 *       colors through the same settings), and the tree selection is
 *       restored on the selected interval's new row. The dialog-free
 *       counterpart of onZoneColorClicked; tests drive it directly.
 */
void MainWindowUI::applyZoneColor (qsizetype zoneIndex, const QColor &color)
{
  if (zoneIndex < 0
      || zoneIndex >= static_cast<qsizetype> (m_zoneColorButtons.size ()))
    {
      return;
    }
  m_zoneColors.setZoneColor (zoneOfIndex (zoneIndex), color);
  applyZoneColorStyle (
      *m_zoneColorButtons.at (static_cast<std::size_t> (zoneIndex)), color);
  refreshModelAndView ();
  // The tree rebuild drops the selection; restore it on the selected
  // interval's new row.
  if (const auto selected{ selectedInterval () }; selected)
    {
      selectItemInTree (m_workoutTreeModel->itemForInterval (*selected));
    }
}

/**
 * @brief Styles a zone color square as a flat rounded button.
 *
 * @param button The zone's color button to style.
 * @param color The color the button displays.
 * @post The button shows @p color as a rounded rectangle without a button
 *       frame, keeping the look of the former color QLabel while staying
 *       clickable.
 */
void MainWindowUI::applyZoneColorStyle (QPushButton &button,
                                        const QColor &color)
{
  button.setStyleSheet (
      QString ("background-color: %1; border-radius: 3px; border: none;")
          .arg (color.name ()));
}
