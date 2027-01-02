module mainwindow;

import std;
import Qt;
import workoutlib;
import filehandling;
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
  updateWindowTitle ();
  // The new workout has no selected interval yet, so no differing targets
  // are on display; the flag follows the next populated selection.
  m_intensityTargetsDiffer = false;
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
 * @post Without a file association saveFileAs runs instead. When the file's
 *       format cannot store differing low and high targets, the user is asked
 *       how to continue before anything is written. On a successful save the
 *       clean state is marked; on failure a critical error dialog reports the
 *       reason and the workout stays dirty.
 */
void MainWindowUI::saveFile ()
{
  if (m_fileName.isEmpty ())
    {
      saveFileAs ();
      return;
    }

  std::filesystem::path file (m_fileName.toStdString ());
  if (!resolveLowHighSaveChoice (file))
    {
      return;
    }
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
 *       formats the current workout can be written to, and preselects the
 *       current file name; an accepted, non-empty selection is finalized
 *       (extension completion, overwrite confirmation) and saved via
 *       saveFileAsSelected.
 */
void MainWindowUI::saveFileAs ()
{
  const auto selectedFile{ saveFileDialog (allowedSaveFormats ()) };
  if (selectedFile)
    {
      saveFileAsSelected (selectedFile);
    }
}

/**
 * @brief Opens the modal save dialog and returns the chosen file.
 *
 * @param formats The formats to offer, in display order; one name-filter
 *        entry per format. The dialog starts in the documents directory and
 *        preselects the current file name when there is one.
 * @return The selected file — completed with the extension of the selected
 *         filter's format when the name carries none — or nullopt when the
 *         dialog is cancelled, the selection is empty, or the overwrite of
 *         an existing file is declined.
 */
std::optional<std::filesystem::path>
MainWindowUI::saveFileDialog (std::span<const SaveFileFormat> formats)
{
  const auto defaultDir
      = QStandardPaths::writableLocation (QStandardPaths::DocumentsLocation);

  QFileDialog dialog (this, QObject::tr ("Save workout as"));
  dialog.setFileMode (QFileDialog::AnyFile);
  dialog.setAcceptMode (QFileDialog::AcceptMode::AcceptSave);
  dialog.setNameFilter (saveFiltersFor (formats));
  dialog.setDirectory (defaultDir);
  if (!m_fileName.isEmpty ())
    {
      dialog.selectFile (m_fileName);
    }

  if (dialog.exec () != QDialog::Accepted)
    {
      return std::nullopt;
    }
  const auto fileName{ dialog.selectedFiles ().value (0) };
  if (fileName.isEmpty ())
    {
      return std::nullopt;
    }
  return finalizeSaveTarget (std::filesystem::path{ fileName.toStdString () },
                             selectedSaveFormat (dialog, formats));
}

/**
 * @brief Completes and validates a save target without a dialog.
 *
 * @param file The target the save dialog returned.
 * @param format The format the dialog's selected filter offers; it supplies
 *        the extension for a name that carries none.
 * @return The finalized target, or nullopt when the overwrite is declined.
 * @post A name without any extension gains @p format's extension; a name
 *       that already carries one is kept as typed — an unknown extension is
 *       reported by the save itself. Only a completed name is confirmed
 *       before it replaces an existing file, because a name that already
 *       carried an extension was confirmed by the dialog itself.
 */
std::optional<std::filesystem::path>
MainWindowUI::finalizeSaveTarget (const std::filesystem::path &file,
                                  SaveFileFormat format) const
{
  std::filesystem::path target{ file };
  bool extensionAppended{ false };
  if (target.extension ().empty ())
    {
      target.replace_extension (saveFormatExtension (format));
      extensionAppended = true;
    }
  if (extensionAppended && std::filesystem::exists (target)
      && !m_overwritePrompt (target))
    {
      return std::nullopt;
    }
  return target;
}

/**
 * @brief Builds the file extension of one save format.
 *
 * @param format The file format to describe.
 * @return The extension with its leading dot, e.g. ".fit". Every
 *         SaveFileFormat enumerator is handled; the trailing unreachable
 *         documents that no other value exists.
 */
std::string_view MainWindowUI::saveFormatExtension (SaveFileFormat format)
{
  switch (format)
    {
    case SaveFileFormat::Fit: return ".fit";
    case SaveFileFormat::Plan: return ".plan";
    case SaveFileFormat::Erg: return ".erg";
    case SaveFileFormat::Mrc: return ".mrc";
    }
  // SaveFileFormat is a closed scoped enum and every format is handled
  // above, so this point is unreachable.
  std::unreachable ();
}

/**
 * @brief Resolves the format whose filter entry the dialog currently shows.
 *
 * @param dialog The accepted save dialog.
 * @param formats The formats the dialog's filter list was built from.
 * @return The format at the selected filter's position; the list is built
 *         from @p formats, so the position always matches one of them. A
 *         mismatch falls back to the first format, which every workout can
 *         be written to.
 */
SaveFileFormat
MainWindowUI::selectedSaveFormat (const QFileDialog &dialog,
                                  std::span<const SaveFileFormat> formats)
{
  const auto filterIndex
      = dialog.nameFilters ().indexOf (dialog.selectedNameFilter ());
  if (filterIndex < 0)
    {
      // The selection cannot leave the list built from formats; the first
      // format (FIT) stores every intensity kind.
      return formats.front ();
    }
  return Workouts::spanAt (formats, static_cast<std::size_t> (filterIndex));
}

/**
 * @brief Asks the user to confirm replacing an existing save target.
 *
 * @param file The existing file the workout would replace.
 * @return true only when the user answers Yes; the dialog defaults to No.
 */
bool MainWindowUI::askOverwriteConfirmation (const std::filesystem::path &file)
{
  const auto answer = QMessageBox::question (
      this, QObject::tr ("Save workout as"),
      // The %1 marker is required: QString::arg() silently drops the
      // argument when the string contains no place marker.
      QString (QObject::tr ("%1 already exists. Do you want to replace it?"))
          .arg (QString::fromStdString (file.string ())),
      QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
  return answer == QMessageBox::Yes;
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
{ return saveFiltersFor (allowedSaveFormats ()); }

/**
 * @brief Builds the name filter of the formats that store single targets.
 *
 * @return The FIT and PLAN filter entries joined with Qt's multi-filter
 *         separator; those are the only formats that support low/high
 *         intensity pairs, so a save target needing the low/high choice is
 *         redirected to them.
 */
QString MainWindowUI::compatibleSaveFileFilter ()
{ return saveFiltersFor (compatibleSaveFileFormats ()); }

/**
 * @brief Lists the formats that store a single intensity target.
 *
 * @return FIT and PLAN in display order; those are the only formats that
 *         support low/high intensity pairs, so a save target needing the
 *         low/high choice is redirected to them.
 */
std::array<SaveFileFormat, 2> MainWindowUI::compatibleSaveFileFormats ()
{
  return std::array<SaveFileFormat, 2>{
    SaveFileFormat::Fit,
    SaveFileFormat::Plan,
  };
}

/**
 * @brief Builds a name filter from a list of save formats.
 *
 * @param formats The formats to describe, in display order.
 * @return One entry per format (saveFormatFilterText), joined with Qt's
 *         multi-filter separator ";;"; empty when no format is listed.
 */
QString MainWindowUI::saveFiltersFor (std::span<const SaveFileFormat> formats)
{
  QStringList filters;
  for (const auto format : formats)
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
 * @param selectedFile The finalized target file; an empty optional is
 *        ignored.
 * @post When the file's format cannot store differing low and high targets,
 *       the user is asked how to continue before anything is written. On
 *       success the file name is adopted and the clean state is marked; on
 *       failure a critical error dialog reports the reason.
 */
void MainWindowUI::saveFileAsSelected (
    const std::optional<std::filesystem::path> &selectedFile)
{
  if (!selectedFile)
    {
      return;
    }
  const std::filesystem::path &file{ *selectedFile };
  if (!resolveLowHighSaveChoice (file))
    {
      return;
    }
  if (auto result{ m_workout->saveFile (file) }; result)
    {
      m_fileName = QString::fromStdString (file.string ());
      updateWindowTitle ();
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
 * @brief Tests whether a save target needs the low/high choice.
 *
 * @param file The file the workout would be written to.
 * @return true when the editor's low and high targets currently differ
 *         (m_intensityTargetsDiffer) and @p file's format cannot store a
 *         low/high pair (ERG and Mrc); a file with an unknown extension
 *         needs no choice here — the save itself reports the invalid format.
 */
bool MainWindowUI::needsLowHighChoice (const std::filesystem::path &file) const
{
  if (!m_intensityTargetsDiffer)
    {
      return false;
    }
  const auto fileType{ Workouts::getFileType (file) };
  return fileType.has_value ()
         && (*fileType == Workouts::FileType::Erg
             || *fileType == Workouts::FileType::Mrc);
}

/**
 * @brief Asks the user how to continue when the target cannot store the
 *        differing targets.
 *
 * @return ChangeFormat, UseLow, UseHigh for the matching custom button, or
 *         Cancel when the dialog is cancelled, rejected, or no custom button
 *         was clicked. The question dialog offers one button per answer plus
 *         the standard cancel button.
 */
LowHighSaveChoice MainWindowUI::askLowHighSaveChoice ()
{
  // The answer is recorded through the buttons' clicked signals rather than
  // the dialog result: a custom button click always emits clicked(), so the
  // choice is deterministic regardless of how QMessageBox maps button roles
  // onto its exec() result.
  auto choice{ LowHighSaveChoice::Cancel };
  QMessageBox dialog (this);
  dialog.setIcon (QMessageBox::Question);
  dialog.setText (QObject::tr ("The file format cannot store differing low "
                               "and high intensity targets."));
  dialog.setInformativeText (QObject::tr ("How should the workout be saved?"));
  auto *changeFormatButton = dialog.addButton (
      QObject::tr ("Change file format"), QMessageBox::AcceptRole);
  auto *lowValuesButton = dialog.addButton (
      QObject::tr ("Save with low values"), QMessageBox::AcceptRole);
  auto *highValuesButton = dialog.addButton (
      QObject::tr ("Save with high values"), QMessageBox::AcceptRole);
  // The standard cancel button carries the reject role by default and leaves
  // the choice at Cancel.
  dialog.addButton (QMessageBox::Cancel);

  QObject::connect (changeFormatButton, &QAbstractButton::clicked,
                    [&choice] { choice = LowHighSaveChoice::ChangeFormat; });
  QObject::connect (lowValuesButton, &QAbstractButton::clicked,
                    [&choice] { choice = LowHighSaveChoice::UseLow; });
  QObject::connect (highValuesButton, &QAbstractButton::clicked,
                    [&choice] { choice = LowHighSaveChoice::UseHigh; });

  dialog.exec ();
  return choice;
}

/**
 * @brief Applies the user's low/high save choice.
 *
 * @param choice The user's answer to the low/high question.
 * @return true when the caller should proceed with saving to the original
 *         target file (UseLow and UseHigh collapse the workout first);
 *         ChangeFormat reopens the save dialog limited to FIT/PLAN and hands
 *         the result to saveFileAsSelected without proceeding here; Cancel
 *         aborts the save.
 */
bool MainWindowUI::applyLowHighSaveChoice (LowHighSaveChoice choice)
{
  if (choice == LowHighSaveChoice::Cancel)
    {
      return false;
    }
  if (choice == LowHighSaveChoice::ChangeFormat)
    {
      const auto selectedFile = saveFileDialog (compatibleSaveFileFormats ());
      if (selectedFile)
        {
          saveFileAsSelected (selectedFile);
        }
      return false;
    }
  collapseIntensityTargets (choice == LowHighSaveChoice::UseLow
                                ? Workouts::Level::Low
                                : Workouts::Level::High);
  return true;
}

/**
 * @brief Shared guard for the save and save-as paths.
 *
 * @param file The file the workout would be written to.
 * @return true when the save should proceed: the target needs no choice, or
 *         the user's answer collapses the workout. The question itself comes
 *         from m_lowHighChoicePrompt so tests can answer it without a
 *         dialog.
 */
bool MainWindowUI::resolveLowHighSaveChoice (const std::filesystem::path &file)
{
  if (!needsLowHighChoice (file))
    {
      return true;
    }
  return applyLowHighSaveChoice (m_lowHighChoicePrompt ());
}

/**
 * @brief Collapses every interval's targets to the chosen level.
 *
 * @param level The target level every interval collapses to.
 * @post Each interval (sub-intervals at any depth included) carries equal
 *       low and high targets in its own stored unit, the differing-targets
 *       flag is cleared, the views are refreshed, and the panel inputs show
 *       the collapsed targets of the selected interval. The change is marked
 *       dirty so the save actions follow.
 */
void MainWindowUI::collapseIntensityTargets (Workouts::Level level)
{
  if (m_workout == nullptr)
    {
      return;
    }
  const std::size_t intervalCount{ m_workout->getIntervals ().size () };
  for (std::size_t index{ 0 }; index < intervalCount; ++index)
    {
      const std::array<std::size_t, 1> path{ index };
      if (const auto interval{ m_workout->intervalAt (path) }; interval)
        {
          collapseIntervalTargets (*interval.value (), level);
        }
    }
  m_intensityTargetsDiffer = false;
  markDirty ();
  refreshModelAndView ();
  // The panel shows the collapsed targets of the interval it is bound to.
  const auto selected{ selectedPanelInterval () };
  if (selected)
    {
      populateIntervalPanel (selected.value ());
    }
}

/**
 * @brief Collapses one interval's targets and recurses into its sub-intervals.
 *
 * @param interval The interval to collapse.
 * @param level The target level the interval collapses to; the chosen value
 *        is taken from the interval's own intensity, so its stored unit is
 *        kept.
 * @post The interval carries equal low and high targets (its own stored
 *       unit); the same applies to every sub-interval at any depth.
 */
void MainWindowUI::collapseIntervalTargets (Workouts::Interval &interval,
                                            Workouts::Level level)
{
  auto &intensity{ interval.getIntensity () };
  const auto chosen{ intensity.getTarget (level) };
  intensity.setTarget (Workouts::IntensityPair{ chosen, chosen });
  for (auto &subInterval : interval.getSubIntervals ())
    {
      collapseIntervalTargets (subInterval, level);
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
