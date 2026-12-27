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
 * @brief Asks for a workout file and opens the selected one.
 *
 * @post The dialog starts in the documents directory and offers workout
 *       files (*.fit *.plan *.erg *.mrc); an accepted, non-empty selection
 *       is opened via openFileSelected.
 */
void MainWindowUI::openFile ()
{
  const auto defaultDir
      = QStandardPaths::writableLocation (QStandardPaths::DocumentsLocation);

  QFileDialog dialog (this);
  dialog.setFileMode (QFileDialog::ExistingFile);
  dialog.setNameFilter (tr ("Workout files (*.fit *.plan *.erg *.mrc)"));
  dialog.setFilter (QDir::Files | QDir::Dirs | QDir::Drives | QDir::NoDot
                    | QDir::NoDotAndDotDot);
  dialog.setDirectory (defaultDir);

  if (dialog.exec () == QDialog::Accepted)
    {
      const auto fileName{ dialog.selectedFiles ().value (0) };
      if (!fileName.isEmpty ())
        {
          openFileSelected (std::optional<QString>{ fileName });
        }
    }
}

/**
 * @brief Opens the selected workout file with validation and error dialog.
 *
 * @param selectedFile The file to open; an empty optional is ignored.
 * @post On failure a critical error dialog reports the reason and the
 *       current workout is unchanged; on success the file becomes the
 *       current workout. The injectable counterpart of the dialog-driven
 *       open action, shared by tests and production.
 */
void
MainWindowUI::openFileSelected (const std::optional<QString> &selectedFile)
{
  if (!selectedFile)
    {
      return;
    }
  const std::filesystem::path file{ selectedFile->toStdString () };
  if (const auto result{ loadWorkout (file) }; !result)
    {
      QMessageBox::critical (
          this, QObject::tr ("Error opening file"),
          // The %1 marker is required: QString::arg() silently drops the
          // argument when the string contains no place marker.
          QString (QObject::tr ("Cannot open file. %1"))
              .arg (QString::fromStdString (result.error ())));
    }
}

/**
 * @brief Opens a workout file from disk and adopts it.
 *
 * @param file The file to read.
 * @return Success, or the library's open error propagated as unexpected.
 */
Workouts::voidReturn
MainWindowUI::loadWorkout (const std::filesystem::path &file)
{
  auto opened{ Workouts::openFile (file) };
  if (!opened)
    {
      return std::unexpected (opened.error ());
    }
  return adoptWorkout (
      std::make_unique<Workouts::Workout> (std::move (opened.value ())),
      QString::fromStdString (file.string ()));
}

/**
 * @brief Adopts a freshly opened or created workout as the current one.
 *
 * @param openedWorkout The workout to adopt; must not be null.
 * @param fileName The file the workout came from; empty for a freshly
 *        created workout.
 * @return Success, or the power-zone validation error.
 * @post On success the selections are cleared, the workout and file name
 *       are replaced, the clean state is marked, and the controls, model
 *       and view are synchronized. On failure nothing changes. An adopted
 *       workout is either freshly opened or freshly created: both start
 *       without unsaved changes.
 */
Workouts::voidReturn
MainWindowUI::adoptWorkout (std::unique_ptr<Workouts::Workout> openedWorkout,
                            QString fileName)
{
  if (openedWorkout == nullptr)
    {
      return std::unexpected ("Cannot load a null workout.");
    }
  if (const auto zoneError{ validatePowerZones (*openedWorkout) }; !zoneError)
    {
      return zoneError;
    }

  m_workoutView->clearSelection ();
  clearIntervalSelection ();
  m_workout = std::move (openedWorkout);
  m_fileName = std::move (fileName);
  // An adopted workout is either freshly opened or freshly created: both
  // start without unsaved changes.
  markClean ();
  synchronizeWorkoutControls ();
  refreshModelAndView ();
  return {};
}

/**
 * @brief Starts a fresh workout after confirmation.
 *
 * @post Without workout input nothing happens. Otherwise the user is asked
 *       to confirm erasing all current inputs; on confirmation the initial
 *       empty workout replaces the current one, clearing the intervals,
 *       the file association and the selection, and re-syncing the
 *       controls to the default units.
 */
void MainWindowUI::newWorkoutAction ()
{
  // The button is disabled without input, but a programmatic trigger can
  // still reach this slot; there is nothing to confirm or clear then.
  if (!hasWorkoutInput ())
    {
      return;
    }
  if (!confirmNewWorkout ())
    {
      return;
    }
  // An empty workout always passes the adoption validation; handle the
  // error defensively to honour the nodiscard contract.
  if (!adoptWorkout (std::make_unique<Workouts::Workout> (initialWorkoutName,
                                                          initialWorkoutNotes),
                     QString{}))
    {
      return;
    }
}

/**
 * @brief Asks the user to confirm erasing the current inputs.
 *
 * @return true only when the user answered Yes; the dialog defaults to No.
 */
bool MainWindowUI::confirmNewWorkout ()
{
  const auto answer = QMessageBox::question (
      this, QObject::tr ("New workout"),
      QObject::tr ("Do you really want to start a new Workout? "
                   "This will erase all your current inputs!"),
      QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
  return answer == QMessageBox::Yes;
}

/**
 * @brief Tests whether the workout carries any input to lose.
 *
 * @return true when the workout has intervals or an open file; the New
 *         button is enabled exactly then, so a click always confirms.
 */
bool MainWindowUI::hasWorkoutInput () const
{ return !m_workout->getIntervals ().empty () || !m_fileName.isEmpty (); }

/**
 * @brief Syncs the New action's enabled state with workout input.
 *
 * @post m_newAction is enabled exactly when hasWorkoutInput holds.
 */
void MainWindowUI::updateNewActionState ()
{ m_newAction->setEnabled (hasWorkoutInput ()); }

/**
 * @brief Tests whether unsaved user changes exist on top of input to save.
 *
 * @return true when the dirty flag is set and there is workout input;
 *         metadata edits on an empty workout leave the save actions
 *         disabled, since there is nothing worth writing.
 */
bool MainWindowUI::hasUnsavedChanges () const
{ return m_dirty && hasWorkoutInput (); }

/**
 * @brief Syncs the save actions' enabled state.
 *
 * @post m_saveAction and m_saveAsAction are enabled exactly when
 *       hasUnsavedChanges holds.
 */
void MainWindowUI::updateSaveActionState ()
{
  const auto enabled{ hasUnsavedChanges () };
  m_saveAction->setEnabled (enabled);
  m_saveAsAction->setEnabled (enabled);
}

/**
 * @brief Records a user data change.
 *
 * @post m_dirty is set and the save actions follow immediately.
 */
void MainWindowUI::markDirty ()
{
  m_dirty = true;
  updateSaveActionState ();
}

/**
 * @brief Records a clean state after open, new or a successful save.
 *
 * @post m_dirty is cleared and the save actions are disabled.
 */
void MainWindowUI::markClean ()
{
  m_dirty = false;
  updateSaveActionState ();
}

/**
 * @brief Saves the current workout to its file, or asks for one first.
 *
 * @post Without a file association saveFileAs runs instead. On a successful
 *       save the clean state is marked; on failure a critical error dialog
 *       reports the reason and the workout stays dirty.
 */
void MainWindowUI::saveFile ()
{
  if (m_fileName.isEmpty ())
    {
      saveFileAs ();
      return;
    }

  std::filesystem::path file (m_fileName.toStdString ());
  if (auto retVal{ m_workout->saveFile (file) }; !retVal)
    {
      QMessageBox::critical (
          this, QObject::tr ("Error saving file"),
          // The %1 marker is required: QString::arg() silently drops the
          // argument when the string contains no place marker.
          QString (QObject::tr ("Cannot save file. %1"))
              .arg (QString::fromStdString (retVal.error ())));
      return;
    }
  markClean ();
}

/**
 * @brief Asks for a target file and saves the workout under it.
 *
 * @post The dialog starts in the documents directory, offers only the
 *       formats the current workout can be written to (saveFileFilter), and
 *       preselects the current file name; an accepted, non-empty selection
 *       is saved via saveFileAsSelected.
 */
void MainWindowUI::saveFileAs ()
{
  const auto defaultDir
      = QStandardPaths::writableLocation (QStandardPaths::DocumentsLocation);

  QFileDialog dialog (this, QObject::tr ("Save workout as"));
  dialog.setFileMode (QFileDialog::AnyFile);
  dialog.setAcceptMode (QFileDialog::AcceptMode::AcceptSave);
  // Only the formats the workout can actually be written to are offered.
  dialog.setNameFilter (saveFileFilter ());
  dialog.setDirectory (defaultDir);
  if (!m_fileName.isEmpty ())
    {
      dialog.selectFile (m_fileName);
    }

  if (dialog.exec () == QDialog::Accepted)
    {
      const auto fileName{ dialog.selectedFiles ().value (0) };
      if (!fileName.isEmpty ())
        {
          saveFileAsSelected (std::optional<QString>{ fileName });
        }
    }
}

/**
 * @brief Lists the save formats the current workout can be written to.
 *
 * @return FIT and PLAN always; ERG only when the content is power-only
 *         without %FTP entries, MRC only when it is power-only without
 *         absolute watts. Heart-rate or power-zone content, and workouts
 *         mixing both power kinds, are limited to FIT and PLAN. Drives the
 *         save dialog's name filter.
 */
std::vector<SaveFileFormat> MainWindowUI::allowedSaveFormats () const
{
  const auto intensities{ collectIntensities (*m_workout) };
  std::vector<SaveFileFormat> allowed{
    SaveFileFormat::Fit,
    SaveFileFormat::Plan,
  };
  const bool powerOnly{ !intensities.heartRate && !intensities.powerZone };
  if (powerOnly && !intensities.percentFtp)
    {
      allowed.push_back (SaveFileFormat::Erg);
    }
  if (powerOnly && !intensities.watts)
    {
      allowed.push_back (SaveFileFormat::Mrc);
    }
  return allowed;
}

/**
 * @brief Builds the save dialog's name filter.
 *
 * @return One entry per allowed format (saveFormatFilterText), joined with
 *         Qt's multi-filter separator ";;".
 */
QString MainWindowUI::saveFileFilter () const
{
  QStringList filters;
  for (const auto format : allowedSaveFormats ())
    {
      filters.append (saveFormatFilterText (format));
    }
  return filters.join (QStringLiteral (";;"));
}

/**
 * @brief Builds the dialog filter text of one save format.
 *
 * @param format The file format to describe.
 * @return The translated filter entry, e.g. "FIT files (*.fit)". Every
 *         SaveFileFormat enumerator is handled; the trailing unreachable
 *         documents that no other value exists.
 */
QString MainWindowUI::saveFormatFilterText (SaveFileFormat format)
{
  switch (format)
    {
    case SaveFileFormat::Fit: return QObject::tr ("FIT files (*.fit)");
    case SaveFileFormat::Plan: return QObject::tr ("PLAN files (*.plan)");
    case SaveFileFormat::Erg: return QObject::tr ("ERG files (*.erg)");
    case SaveFileFormat::Mrc: return QObject::tr ("MRC files (*.mrc)");
    }
  // SaveFileFormat is a closed scoped enum and every format is handled
  // above, so this point is unreachable.
  std::unreachable ();
}

/**
 * @brief Saves the workout under the selected file.
 *
 * @param selectedFile The target file; an empty optional is ignored.
 * @post On success the file name is adopted and the clean state is marked;
 *       on failure a critical error dialog reports the reason.
 */
void
MainWindowUI::saveFileAsSelected (const std::optional<QString> &selectedFile)
{
  if (!selectedFile)
    {
      return;
    }
  const std::filesystem::path file{ selectedFile->toStdString () };
  if (auto result{ m_workout->saveFile (file) }; result)
    {
      m_fileName = *selectedFile;
      markClean ();
    }
  else
    {
      QMessageBox::critical (
          this, QObject::tr ("Error saving file"),
          // The %1 marker is required: QString::arg() silently drops the
          // argument when the string contains no place marker.
          QString (QObject::tr ("Cannot save file. %1"))
              .arg (QString::fromStdString (result.error ())));
    }
}

/**
 * @brief Validates the power zones of all top-level intervals.
 *
 * @param workout The workout to validate.
 * @return Success, or the first out-of-range zone error found; sub-intervals
 *         at any depth are included via validateIntervalZones.
 */
Workouts::voidReturn
MainWindowUI::validatePowerZones (const Workouts::Workout &workout)
{
  for (const auto &interval : workout.getIntervals ())
    {
      if (const auto error{ validateIntervalZones (interval) }; !error)
        {
          return error;
        }
    }
  return {};
}

/**
 * @brief Validates one interval's power zones and recurses into its
 *        sub-intervals.
 *
 * @param interval The interval to validate.
 * @return Success, or an error naming the first out-of-range zone (valid
 *         zones are 1-7); a non-power-zone intensity is not checked.
 */
Workouts::voidReturn
MainWindowUI::validateIntervalZones (const Workouts::Interval &interval)
{
  const auto &intensity{ interval.getIntensity () };
  if (intensity.getType () == Workouts::IntensityUnit::PowerZone)
    {
      for (const auto level :
           std::array{ Workouts::Level::Low, Workouts::Level::High })
        {
          const auto zone{ intensity.getTarget (level) };
          if (zone < std::to_underlying (Workouts::PWZ::P1)
              || zone > std::to_underlying (Workouts::PWZ::P7))
            {
              return std::unexpected (
                  std::format ("Power zone {} is out of range (1-7).", zone));
            }
        }
    }
  for (const auto &subInterval : interval.getSubIntervals ())
    {
      if (const auto error{ validateIntervalZones (subInterval) }; !error)
        {
          return error;
        }
    }
  return {};
}
