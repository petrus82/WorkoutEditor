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
 * @brief Determines the intensity basis a workout's content implies.
 *
 * @param workout The workout whose intensities are examined.
 * @return HeartRate when the workout carries heart-rate intensities;
 *         otherwise the window's current basis is kept.
 */
IntensityBasis
MainWindowUI::basisForWorkout (const Workouts::Workout &workout) const
{
  return collectIntensities (workout).heartRate ? IntensityBasis::HeartRate
                                                : m_intensityBasis;
}

/**
 * @brief Collects the intensity kinds a workout carries.
 *
 * @param workout The workout to inspect, sub-intervals at any depth
 *        included.
 * @return The WorkoutIntensities flags of the collected kinds; drives the
 *         workout-type sync and the save-format limits.
 */
MainWindowUI::WorkoutIntensities
MainWindowUI::collectIntensities (const Workouts::Workout &workout)
{
  WorkoutIntensities intensities;
  for (const auto &interval : workout.getIntervals ())
    {
      collectIntervalIntensities (interval, intensities);
    }
  return intensities;
}

/**
 * @brief Records one interval's intensity kind and recurses into its
 *        sub-intervals.
 *
 * @param interval The interval whose intensity kind is classified.
 * @param intensities The accumulator updated in place with the interval's
 *        kind and those of all its sub-intervals.
 */
void MainWindowUI::collectIntervalIntensities (
    const Workouts::Interval &interval,
    MainWindowUI::WorkoutIntensities &intensities)
{
  using Workouts::IntensityUnit;
  switch (interval.getIntensity ().getType ())
    {
    case IntensityUnit::Watts: intensities.watts = true; break;
    case IntensityUnit::PercentFTP: intensities.percentFtp = true; break;
    case IntensityUnit::PowerZone: intensities.powerZone = true; break;
    case IntensityUnit::HeartRateBPM:
    case IntensityUnit::PercentMaxHR:
    case IntensityUnit::HeartRateZone: intensities.heartRate = true; break;
    }
  for (const auto &subInterval : interval.getSubIntervals ())
    {
      collectIntervalIntensities (subInterval, intensities);
    }
}

/**
 * @brief Writes the capacity spinbox value to the workout's capacity.
 *
 * @param value The new capacity (FTP watts or max heart rate bpm).
 * @post Runs only for user edits (m_rebindingCapacity guards the rebound).
 *       In heart-rate mode the max heart rate is set and the intensity unit
 *       combo is rebuilt when heart-rate units become (un)available with it;
 *       in power mode the FTP is set. The dirty state is marked and the
 *       model and view are refreshed.
 */
void MainWindowUI::onCapacityChanged (int value)
{
  if (m_rebindingCapacity)
    {
      return;
    }
  if (m_intensityBasis == IntensityBasis::HeartRate)
    {
      Workouts::Workout::setMaxHeartRate (static_cast<std::uint8_t> (value));
      // Heart-rate units become available (or unavailable) with the
      // max heart rate; rebuild the unit combo when that state flips.
      const bool unitsAvailable{ Workouts::Workout::getMaxHeartRate () > 0 };
      if (unitsAvailable != (m_intensityUnitBox->count () > 0))
        {
          populateIntensityUnitBox ();
        }
    }
  else
    {
      Workouts::Workout::setFtp (static_cast<std::uint16_t> (value));
    }
  markDirty ();
  refreshModelAndView ();
}

/**
 * @brief Switches the workout's intensity basis.
 *
 * @post An unchanged basis is a no-op. Switching to a different basis erases
 *       the existing intervals after confirmation (declining reverts the
 *       combo); the selection is cleared, the dirty state is marked, the
 *       model and view are refreshed, the capacity spinbox is rebound, the
 *       intensity unit combo is rebuilt, and the sub-interval input is reset
 *       to the default intensity (it belonged to the old basis' units).
 */
void MainWindowUI::onWorkoutTypeChanged ()
{
  const auto basis = static_cast<IntensityBasis> (
      m_workoutTypeBox->currentData ().toUInt ());
  if (basis == m_intensityBasis)
    {
      return;
    }
  // Switching the basis invalidates existing intervals (they carry the
  // other basis' units), so ask before erasing them.
  if (!m_workout->getIntervals ().empty ()
      && !confirmWorkoutTypeChange (basis))
    {
      // Declined: revert the combo. The re-entrant handler call sees the
      // unchanged basis and returns early, so no guard is needed.
      m_workoutTypeBox->setCurrentIndex (
          static_cast<int> (std::to_underlying (m_intensityBasis)));
      return;
    }
  m_intensityBasis = basis;
  m_workout->setIntervals (Workouts::Intervals{});
  // Erasing the old intervals is an unsaved change; an empty workout
  // still leaves the save actions disabled via hasWorkoutInput.
  markDirty ();
  clearIntervalSelection ();
  refreshModelAndView ();
  rebindCapacitySpinbox ();
  populateIntensityUnitBox ();
  // The sub-interval input belonged to the old basis' units; reset it.
  m_subIntervalIntensity->setValue (defaultIntensity);
}

/**
 * @brief Asks the user to confirm switching the intensity basis.
 *
 * @param basis The basis the workout would switch to.
 * @return true only when the user answered Yes; the dialog names the target
 *         basis and defaults to No.
 */
bool MainWindowUI::confirmWorkoutTypeChange (IntensityBasis basis)
{
  const auto basisName = basis == IntensityBasis::HeartRate
                             ? QObject::tr ("heart rate")
                             : QObject::tr ("power");
  const auto answer = QMessageBox::question (
      this, QObject::tr ("Change workout type"),
      QObject::tr ("Do you really want to change to a %1 based Workout? "
                   "This will erase all your current inputs!")
          .arg (basisName),
      QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
  return answer == QMessageBox::Yes;
}

/**
 * @brief Re-points the capacity spinbox at the current basis' capacity.
 *
 * @post The label, suffix, range and value follow the basis (max heart rate
 *       in heart-rate mode, FTP in power mode); the rebound setValue is
 *       suppressed via m_rebindingCapacity so it does not write back to the
 *       workout.
 */
void MainWindowUI::rebindCapacitySpinbox ()
{
  m_rebindingCapacity = true;
  if (m_intensityBasis == IntensityBasis::HeartRate)
    {
      m_capacityLabel->setText (QObject::tr ("Max HR: "));
      m_ftpSpinBox->setSuffix (QObject::tr (" bpm"));
      m_ftpSpinBox->setRange (heartRateMinBpm, heartRateMaxBpm);
      m_ftpSpinBox->setValue (
          static_cast<int> (Workouts::Workout::getMaxHeartRate ()));
    }
  else
    {
      m_capacityLabel->setText (QObject::tr ("FTP: "));
      m_ftpSpinBox->setSuffix (QObject::tr (" watts"));
      m_ftpSpinBox->setRange (ftpMinWatts, ftpMaxWatts);
      m_ftpSpinBox->setValue (static_cast<int> (Workouts::Workout::getFtp ()));
    }
  m_rebindingCapacity = false;
}

/**
 * @brief Rebuilds the intensity unit combo for the current basis.
 *
 * @post Power mode offers watts, %FTP and power zone with %FTP selected as
 *       the default intensity unit; heart-rate mode offers the heart-rate
 *       units only once a max heart rate is set. Signals are blocked so the
 *       rebuild does not masquerade as a user unit change (which would
 *       convert and write back the fields); the intensity suffixes are
 *       refreshed and m_previousIntensityUnit tracks the resolved current
 *       unit (the sub-interval input now represents it).
 */
void MainWindowUI::populateIntensityUnitBox ()
{
  m_intensityUnitBox->blockSignals (true);
  m_intensityUnitBox->clear ();
  const auto addUnit
      = [this] (Workouts::IntensityUnit unit, const QString &text)
    {
      m_intensityUnitBox->addItem (
          text, QVariant::fromValue (std::to_underlying (unit)));
    };
  if (m_intensityBasis == IntensityBasis::Power)
    {
      addUnit (Workouts::IntensityUnit::Watts, QObject::tr ("Watts"));
      addUnit (Workouts::IntensityUnit::PercentFTP, QObject::tr ("\% FTP"));
      addUnit (Workouts::IntensityUnit::PowerZone, QObject::tr ("Power Zone"));
      // Percent FTP is the default intensity unit for power workouts;
      // the item was just added, so findData always resolves it.
      m_intensityUnitBox->setCurrentIndex (
          m_intensityUnitBox->findData (QVariant::fromValue (
              std::to_underlying (Workouts::IntensityUnit::PercentFTP))));
    }
  else if (Workouts::Workout::getMaxHeartRate () > 0)
    {
      addUnit (Workouts::IntensityUnit::HeartRateBPM,
               QObject::tr ("Heart Rate"));
      addUnit (Workouts::IntensityUnit::PercentMaxHR,
               QObject::tr ("\% Max Heart Rate"));
      addUnit (Workouts::IntensityUnit::HeartRateZone,
               QObject::tr ("Heart Rate Zone"));
    }
  m_intensityUnitBox->blockSignals (false);
  updateIntensitySuffixes ();
  // The sub-interval input now represents the new current unit.
  m_previousIntensityUnit
      = currentIntensityUnit ().value_or (m_previousIntensityUnit);
}

/**
 * @brief Updates the intensity spinboxes' unit suffixes.
 *
 * @post The low and high target spinboxes and the sub-interval intensity
 *       spinbox show the unit combo's current text as suffix, when those
 *       widgets exist.
 */
void MainWindowUI::updateIntensitySuffixes ()
{
  const auto unitText{ m_intensityUnitBox->currentText () };
  if (m_intensityValueLow != nullptr)
    {
      m_intensityValueLow->setSuffix (" " + unitText);
    }
  if (m_intensityValueHigh != nullptr)
    {
      m_intensityValueHigh->setSuffix (" " + unitText);
    }
  if (m_subIntervalIntensity != nullptr)
    {
      m_subIntervalIntensity->setSuffix (" " + unitText);
    }
}

/**
 * @brief Reads the intensity unit selected in the unit combo.
 *
 * @return The selected Workouts::IntensityUnit, or nullopt when the combo's
 *         current item carries no valid data.
 */
std::optional<Workouts::IntensityUnit> MainWindowUI::currentIntensityUnit ()
{
  const auto data{ m_intensityUnitBox->currentData () };
  if (!data.isValid ())
    {
      return std::nullopt;
    }
  return static_cast<Workouts::IntensityUnit> (data.toUInt ());
}

/**
 * @brief Handles a user intensity unit change.
 *
 * @post The intensity suffixes are refreshed; when the combo carries a unit,
 *       the selected interval's intensity and the sub-interval input are
 *       converted to it, and m_previousIntensityUnit tracks the new unit.
 */
void MainWindowUI::onIntensityUnitChanged ()
{
  updateIntensitySuffixes ();
  const auto unit{ currentIntensityUnit () };
  if (!unit)
    {
      return;
    }
  convertSelectedIntensityToUnit (*unit);
  convertSubIntensityInputToUnit (*unit);
  m_previousIntensityUnit = *unit;
}

/**
 * @brief Converts the selected interval's intensity to a new unit.
 *
 * @param unit The unit to convert the interval's intensity to.
 * @post Without a selection or without a convertible intensity nothing
 *       changes. Otherwise the low and high targets are converted via the
 *       workoutlib getters, clamped to the spinbox range, written back to
 *       the model in the new unit, the dirty state is marked, the model and
 *       view are refreshed, and the interval's tree row is re-selected.
 */
void
MainWindowUI::convertSelectedIntensityToUnit (Workouts::IntensityUnit unit)
{
  const auto selected{ selectedInterval () };
  if (!selected)
    {
      return;
    }
  auto *interval{ *selected };
  auto intensity{ interval->getIntensity () };
  const auto convertedLow
      = convertIntensityToUnit (intensity, unit, Workouts::Level::Low);
  const auto convertedHigh
      = convertIntensityToUnit (intensity, unit, Workouts::Level::High);
  if (!convertedLow || !convertedHigh)
    {
      return;
    }
  const auto clampedLow = std::clamp<int> (static_cast<int> (*convertedLow), 1,
                                           intensityMaxValue);
  const auto clampedHigh = std::clamp<int> (static_cast<int> (*convertedHigh),
                                            1, intensityMaxValue);
  m_populatingFields = true;
  m_intensityValueLow->setValue (clampedLow);
  m_intensityValueHigh->setValue (clampedHigh);
  m_populatingFields = false;
  m_intensityTargetsDiffer = clampedLow != clampedHigh;
  interval->setIntensity (Workouts::Intensity{
      Workouts::IntensityPair{ static_cast<std::uint16_t> (clampedLow),
                               static_cast<std::uint16_t> (clampedHigh) },
      unit });
  markDirty ();
  refreshModelAndView ();
  selectItemInTree (m_workoutTreeModel->itemForInterval (interval));
}

/**
 * @brief Converts the sub-interval input value from the previous unit.
 *
 * @param unit The unit to convert the input value to.
 * @post No write-back path: the input only feeds addSubIntervalAction. When
 *       the conversion fails the input is unchanged; otherwise it is clamped
 *       to the spinbox range.
 */
void
MainWindowUI::convertSubIntensityInputToUnit (Workouts::IntensityUnit unit)
{
  auto intensity = Workouts::Intensity{
    Workouts::IntensityPair{
        static_cast<std::uint16_t> (m_subIntervalIntensity->value ()),
        static_cast<std::uint16_t> (m_subIntervalIntensity->value ()) },
    m_previousIntensityUnit
  };
  const auto converted{ convertIntensityToUnit (intensity, unit) };
  if (!converted)
    {
      return;
    }
  m_subIntervalIntensity->setValue (
      std::clamp<int> (static_cast<int> (*converted), 1, intensityMaxValue));
}

/**
 * @brief Converts an intensity's target into a unit via the workoutlib
 * getters.
 *
 * @param intensity The intensity to read the target from.
 * @param unit The unit to convert into.
 * @param level The target level to read; defaults to Low on the declaration.
 * @return The converted value, or unexpected when the library cannot
 *         convert. Every IntensityUnit is handled; the trailing unreachable
 *         documents that no other value exists, avoiding a misleading
 *         "unknown unit" error path that can never occur.
 */
Workouts::uintReturn
MainWindowUI::convertIntensityToUnit (Workouts::Intensity &intensity,
                                      Workouts::IntensityUnit unit,
                                      Workouts::Level level)
{
  using namespace Workouts;
  switch (unit)
    {
    case IntensityUnit::Watts: return intensity.getWatts (level);
    case IntensityUnit::PercentFTP: return intensity.getPercentFTP (level);
    case IntensityUnit::PowerZone: return intensity.getPowerZone (level);
    case IntensityUnit::HeartRateBPM: return intensity.getHeartRateBPM (level);
    case IntensityUnit::PercentMaxHR: return intensity.getPercentMaxHR (level);
    case IntensityUnit::HeartRateZone:
      return intensity.getHeartRateZone (level);
    }
  // IntensityUnit is a closed scoped enum and every unit is handled above,
  // so this point is unreachable. std::unreachable documents that without
  // a misleading "unknown unit" error path that can never occur.
  std::unreachable ();
}

/**
 * @brief Switches the duration display unit between seconds and minutes.
 *
 * @post The duration and sub-interval spinboxes are reconfigured (range,
 *       decimals, suffix) and their shown values are converted (45 s <->
 *       0.75 min); the model always stores seconds. The plot's time axis
 *       follows the new unit.
 */
void MainWindowUI::onDurationUnitChanged ()
{
  const bool inMinutes{ durationInMinutes () };
  const double previousDuration{ m_durationValue->value () };
  const double previousSubDuration{ m_subIntervalDuration->value () };
  m_populatingFields = true;
  configureDurationSpinbox (*m_durationValue, inMinutes);
  configureDurationSpinbox (*m_subIntervalDuration, inMinutes);
  m_durationValue->setValue (inMinutes ? previousDuration / secondsPerMinute
                                       : previousDuration * secondsPerMinute);
  m_subIntervalDuration->setValue (
      inMinutes ? previousSubDuration / secondsPerMinute
                : previousSubDuration * secondsPerMinute);
  m_populatingFields = false;
  m_workoutView->setTimeAxisInMinutes (inMinutes);
}

/**
 * @brief Tests whether the duration unit is minutes.
 *
 * @return true when the duration unit combo selects the minutes entry.
 */
bool MainWindowUI::durationInMinutes () const
{ return m_durationUnitBox->currentIndex () == minutesDurationUnitIndex; }

/**
 * @brief Computes the panel's default duration value.
 *
 * @return defaultDurationSeconds (60 s) displayed in the current unit
 *         (1.00 min with the default minutes unit).
 */
double MainWindowUI::defaultDurationValue () const
{
  return durationInMinutes ()
             ? static_cast<double> (defaultDurationSeconds) / secondsPerMinute
             : static_cast<double> (defaultDurationSeconds);
}

/**
 * @brief Configures a duration spinbox for a display unit.
 *
 * @param spinbox The spinbox to configure.
 * @param inMinutes true for minutes (minDurationMinutes to
 *        maxDurationMinutes, durationMinuteDecimals decimals, " min"
 *        suffix); false for seconds (1 to maxDurationSeconds, 0 decimals,
 *        " sec" suffix).
 * @post The spinbox's range, decimals and suffix match @p inMinutes.
 */
void MainWindowUI::configureDurationSpinbox (QDoubleSpinBox &spinbox,
                                             bool inMinutes)
{
  if (inMinutes)
    {
      spinbox.setRange (minDurationMinutes, maxDurationMinutes);
      spinbox.setDecimals (durationMinuteDecimals);
      spinbox.setSuffix (QStringLiteral (" min"));
    }
  else
    {
      spinbox.setRange (1, maxDurationSeconds);
      spinbox.setDecimals (0);
      spinbox.setSuffix (QStringLiteral (" sec"));
    }
}
