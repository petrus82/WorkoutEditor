module workoutview;

import std;
import Qt;
import signal;
import color;
import workoutmodel;
import workoutlib;
import qobjectptr;

using namespace Colors;
using namespace Workouts;

namespace
{
// Converts 100 % onto the zone percentage scale.
constexpr double percentScale{ 100.0 };

// The upper percentage bound of a power zone in watts: the library's zone
// table (pwZone.Z1..Z7, a const rather than constexpr global) indexed by the
// zone's underlying value (P1..P7 are 1..7).
double zoneUpperWatts (Workouts::PWZ zone, double ftp)
{
  const std::array<std::uint8_t, Colors::powerZoneCount> upperPercents{
    Workouts::pwZone.Z1.second, Workouts::pwZone.Z2.second,
    Workouts::pwZone.Z3.second, Workouts::pwZone.Z4.second,
    Workouts::pwZone.Z5.second, Workouts::pwZone.Z6.second,
    Workouts::pwZone.Z7.second,
  };
  const auto upperPercent{ upperPercents.at (std::to_underlying (zone) - 1) };
  return static_cast<double> (upperPercent) * ftp / percentScale;
}
} // namespace

/**
 * @brief Constructs the workout plot view and builds its axis-range controls.
 *
 * @param workout The workout to plot; may be nullptr, in which case nothing
 *        is drawn until a workout is reloaded.
 * @param zoneColors Resolves the fill colours of the plotted intervals.
 * @param parent The Qt parent widget owning the view.
 * @pre @p workout and @p zoneColors must outlive the view; the view never
 *      takes ownership of either.
 * @post The widget is fully built: the axis-range buttons exist, are wired
 *       to their slots, laid out, and state-enabled, and the widget is ready
 *       to paint and react to input.
 */
WorkoutView::WorkoutView (const Workout *workout, const ZoneColors &zoneColors,
                          QWidget *parent)
    : QWidget (parent), m_workout (workout), m_zoneColors (zoneColors)
{ createAxisRangeButtons (); }

/**
 * @brief Sets the visible upper limit of the power axis.
 *
 * @param watts The desired axis maximum in watts.
 * @post m_maxPower equals qMax(minimumAxisValue, @p watts) — a value below
 *       the axis floor is clamped up; the button states and the repaint are
 *       refreshed by refreshAxisRanges.
 */
void WorkoutView::setMaxPower (double watts)
{
  m_maxPower = qMax (minimumAxisValue, watts);
  refreshAxisRanges ();
}

/**
 * @brief Sets the watt tick spacing of the power axis.
 *
 * @param watts The desired tick spacing in watts.
 * @post m_powerStep equals qMax(minimumAxisValue, @p watts); only a repaint
 *       is scheduled, because the tick spacing does not change the axis
 *       limits or the button states.
 */
void WorkoutView::setPowerStep (double watts)
{
  m_powerStep = qMax (minimumAxisValue, watts);
  update ();
}

/**
 * @brief Sets the visible upper limit of the time axis.
 *
 * @param minutes The desired axis maximum in minutes; rounded to the nearest
 *        whole duration step so the last tick lands on the axis edge.
 * @post m_maxDuration is a multiple of m_durationStep and at least
 *       minimumAxisValue; the button states and the repaint are refreshed by
 *       refreshAxisRanges.
 */
void WorkoutView::setMaxDuration (double minutes)
{
  m_maxDuration = qMax (minimumAxisValue,
                        qRound (minutes / m_durationStep) * m_durationStep);
  refreshAxisRanges ();
}

/**
 * @brief Sets the minute tick spacing of the time axis.
 *
 * @param minutes The desired tick spacing in minutes.
 * @post m_durationStep equals qMax(minimumAxisValue, @p minutes); only a
 *       repaint is scheduled, because the tick spacing does not change the
 *       axis limits or the button states.
 */
void WorkoutView::setDurationStep (double minutes)
{
  m_durationStep = qMax (minimumAxisValue, minutes);
  update ();
}

/**
 * @brief Switches the time axis display between minutes and seconds.
 *
 * @param inMinutes true to label the axis in minutes, false for seconds.
 *        The model always keeps durations in seconds; only the displayed
 *        caption and tick labels follow this flag.
 * @post The caption and the tick labels follow @p inMinutes and a repaint
 *       is scheduled.
 */
void WorkoutView::setTimeAxisInMinutes (bool inMinutes)
{
  m_timeAxisInMinutes = inMinutes;
  update ();
}

/**
 * @brief Widens the visible power axis range by one step.
 *
 * @post m_maxPower grows by powerRangeStep but never beyond
 *       maximumPowerRange; a range already at the ceiling is unchanged. The
 *       button states and the repaint are refreshed.
 */
void WorkoutView::increasePowerAxisRange ()
{
  m_maxPower = std::max (
      m_maxPower, qMin (m_maxPower + powerRangeStep, maximumPowerRange));
  refreshAxisRanges ();
}

/**
 * @brief Narrows the visible power axis range by one step.
 *
 * @post m_maxPower shrinks by powerRangeStep but never below
 *       minimumPowerRange; a range already at the floor is unchanged. The
 *       button states and the repaint are refreshed.
 */
void WorkoutView::decreasePowerAxisRange ()
{
  m_maxPower = std::min (
      m_maxPower, qMax (m_maxPower - powerRangeStep, minimumPowerRange));
  refreshAxisRanges ();
}

/**
 * @brief Widens the visible time axis range by one step.
 *
 * @post m_maxDuration grows by timeRangeStep but never beyond
 *       maximumTimeRange; a range already at the ceiling is unchanged. The
 *       button states and the repaint are refreshed.
 */
void WorkoutView::increaseTimeAxisRange ()
{
  m_maxDuration = std::max (
      m_maxDuration, qMin (m_maxDuration + timeRangeStep, maximumTimeRange));
  refreshAxisRanges ();
}

/**
 * @brief Narrows the visible time axis range by one step.
 *
 * @post m_maxDuration shrinks by timeRangeStep but never below
 *       minimumTimeRange; a range already at the floor is unchanged. The
 *       button states and the repaint are refreshed.
 */
void WorkoutView::decreaseTimeAxisRange ()
{
  m_maxDuration = std::min (
      m_maxDuration, qMax (m_maxDuration - timeRangeStep, minimumTimeRange));
  refreshAxisRanges ();
}

/**
 * @brief Restores the default visible ranges of both axes.
 *
 * @post The power axis maximum is defaultMaxPower and the time axis maximum
 *       is defaultMaxDuration; both setters refresh the button states and
 *       schedule a repaint.
 */
void WorkoutView::resetAxisRanges ()
{
  setMaxPower (defaultMaxPower);
  setMaxDuration (defaultMaxDuration);
}

/**
 * @brief Computes the rectangle the intervals are drawn in.
 *
 * @return The plot area inside the label margins: the widget rectangle minus
 *         the left/bottom margin and the top caption strip. Valid for the
 *         widget's current size.
 */
QRectF WorkoutView::plotArea () const
{
  return QRectF (m_margin, m_topAreaHeight,
                 width () - m_margin - plotRightPadding,
                 height () - m_margin - m_topAreaHeight);
}

/**
 * @brief Computes the rect of the "Watts" caption strip.
 *
 * @return The vertical strip on the left margin where the power caption is
 *         drawn; the power range buttons anchor to it, so tests observe
 *         their placement through this rect.
 */
QRectF WorkoutView::powerAxisCaptionRect () const
{
  return QRectF (wattsLabelLeft, m_margin, m_margin - labelMarginGap,
                 labelStripHeight);
}

/**
 * @brief Computes the rect of the time-axis unit caption.
 *
 * @return The caption rect below the plot frame, right of the time button
 *         row, clamped so its left edge stays inside the widget.
 */
QRectF WorkoutView::timeAxisCaptionRect () const
{
  const QRectF rect = plotArea ();
  const double rightEdge
      = rect.right () - timeAxisButtonRowWidth () - axisRangeSpacing;
  return QRectF (qMax (0.0, rightEdge - minutesLabelWidth),
                 rect.bottom () + minutesLabelBelowOffset, minutesLabelWidth,
                 m_margin - minutesLabelMarginGap);
}

/**
 * @brief Width of the time button row the time caption anchors to.
 *
 * @return The total width of the two time-range buttons including the shared
 *         inter-button spacing.
 */
int WorkoutView::timeAxisButtonRowWidth () const
{
  const std::array<QToolButton *const, 2> timeRow{
    m_decreaseTimeRangeButton,
    m_increaseTimeRangeButton,
  };
  return buttonRowWidth (timeRow);
}

/**
 * @brief The unit label shown below the time axis.
 *
 * @return "Minutes" when the axis displays minutes, "Seconds" otherwise;
 *         follows m_timeAxisInMinutes.
 */
QString WorkoutView::timeAxisCaption () const
{ return m_timeAxisInMinutes ? tr ("Minutes") : tr ("Seconds"); }

/**
 * @brief Formats one time-axis tick label in the displayed unit.
 *
 * @param minutes The tick position in minutes (the model unit).
 * @return The tick value converted to seconds when the axis displays
 *         seconds, truncated to an integer and formatted as a decimal.
 */
QString WorkoutView::timeAxisTickLabel (double minutes) const
{
  const double displayedValue
      = m_timeAxisInMinutes ? minutes : minutes * secondsPerMinute;
  return QString::number (static_cast<int> (displayedValue));
}

/**
 * @brief Maps a duration to its x coordinate inside the plot area.
 *
 * @param minutes The duration in minutes from the start of the workout.
 * @return The widget x coordinate; linear in the duration over m_maxDuration,
 *         so a duration beyond the axis maximum maps past the right edge.
 */
double WorkoutView::getX (double minutes) const
{
  const QRectF rect = plotArea ();
  return rect.left () + (rect.width () * minutes / m_maxDuration);
}

/**
 * @brief Maps a power value to its y coordinate inside the plot area.
 *
 * @param watts The power in watts above the plot baseline.
 * @return The widget y coordinate; zero watts maps to the plot bottom and
 *         m_maxPower to the plot top.
 */
double WorkoutView::getY (double watts) const
{
  const QRectF rect = plotArea ();
  return rect.bottom () - (rect.height () * watts / m_maxPower);
}

/**
 * @brief Switches the view to another workout.
 *
 * @param workout The workout to plot; may be nullptr.
 * @post @p workout becomes the plotted workout. The selection is cleared
 *       when the workout object changes, then revalidated against the new
 *       workout, and the widget is repainted.
 */
void WorkoutView::reload (const Workout *workout)
{
  if (m_workout != workout)
    {
      clearSelection ();
    }
  m_workout = workout;
  revalidateSelection ();
  QWidget::update ();
}

/**
 * @brief Drops the current interval selection.
 *
 * @post m_selectedPath is empty; when a selection existed, the selection
 *       signal is emitted with nullptr and a repaint is scheduled. Does
 *       nothing when no selection is active.
 */
void WorkoutView::clearSelection ()
{
  if (m_selectedPath.empty ())
    {
      return;
    }
  m_selectedPath.clear ();
  m_intervalSelected.emitSignal (nullptr);
  update ();
}

/**
 * @brief Accessor for the interval-selected signal.
 *
 * @return The signal carrying the interval under the last plot click (or
 *         nullptr on a miss); consumers connect to it. The signal object is
 *         owned by the view and must not be reseated.
 */
Signal<const Interval *> &WorkoutView::intervalSelected ()
{ return m_intervalSelected; }

/**
 * @brief Paints the workout plot: frame, both axes with ticks and unit
 *        captions, and every interval of the current workout.
 *
 * @param event The Qt paint event; its region is ignored and the whole
 *        widget is redrawn.
 * @pre The widget is visible; m_workout may be nullptr, in which case only
 *      the frame and axes are drawn.
 * @post The widget shows the plot frame, the watt ticks every m_powerStep
 *       with labels, the time ticks every m_durationStep with labels, the
 *       axis unit captions, and all intervals with the selected one
 *       highlighted.
 */
void WorkoutView::paintEvent (QPaintEvent *)
{
  QPainter painter (this);
  const QRectF rect = plotArea ();

  // background
  painter.fillRect (QRectF (this->rect ()), Qt::white);

  // frame of the plot area
  painter.setPen (QPen (Qt::lightGray, 1));
  painter.setBrush (Qt::NoBrush);
  painter.drawRect (rect);

  // ---- y axis: watts ticks every powerStep() ----
  painter.setPen (Qt::gray);
  for (int tick = 0; tick * m_powerStep <= m_maxPower + tickTolerance; ++tick)
    {
      const double watts = tick * m_powerStep;
      const double tickY = getY (watts);
      painter.drawLine (QPointF (rect.left (), tickY),
                        QPointF (rect.right (), tickY));
      painter.drawText (QRectF (0, tickY - tickLabelTopOffset,
                                m_margin - labelMarginGap, labelStripHeight),
                        Qt::AlignRight | Qt::AlignVCenter,
                        QString::number (int (watts)));
    }

  // ---- x axis: minute ticks every durationStep() ----
  for (int tick = 0; tick * m_durationStep <= m_maxDuration + tickTolerance;
       ++tick)
    {
      const double minute = tick * m_durationStep;
      const double tickX = getX (minute);
      painter.drawLine (QPointF (tickX, rect.top ()),
                        QPointF (tickX, rect.bottom ()));
      painter.drawText (
          QRectF (tickX - (xAxisLabelWidth / 2),
                  rect.bottom () + xAxisLabelBelowOffset, xAxisLabelWidth,
                  m_margin - xAxisLabelMarginGap),
          Qt::AlignHCenter | Qt::AlignTop, timeAxisTickLabel (minute));
    }

  // Add unit labels
  painter.setFont (m_titleFont);
  painter.drawText (powerAxisCaptionRect (), Qt::AlignRight | Qt::AlignVCenter,
                    QString ("Watts"));
  painter.drawText (timeAxisCaptionRect (), Qt::AlignRight | Qt::AlignTop,
                    timeAxisCaption ());
  painter.setFont (m_standardFont);

  paintIntervals (painter);
}

/**
 * @brief Handles plot clicks: toggles the interval under the cursor.
 *
 * @param event The mouse event carrying the click position.
 * @post Clicking the already-selected interval clears the selection;
 *       clicking another interval selects it; a miss clears the selection.
 *       The selection signal is always re-emitted with the new selection
 *       (or nullptr) and the widget is repainted.
 */
void WorkoutView::mousePressEvent (QMouseEvent *event)
{
  const auto *interval{ intervalAt (event->position ()) };
  if (interval != nullptr)
    {
      auto path{ pathOfInterval (interval) };
      if (!path.empty () && path == m_selectedPath)
        {
          m_selectedPath.clear ();
        }
      else
        {
          m_selectedPath = std::move (path);
        }
    }
  else
    {
      m_selectedPath.clear ();
    }
  m_intervalSelected.emitSignal (selectedInterval ());
  QWidget::mousePressEvent (event);
  update ();
}

/**
 * @brief Maps wheel scrolling onto the axis ranges inside the edge bands.
 *
 * @param event The wheel event carrying the scroll delta and position.
 * @post Scrolling up in the left band grows the power range, down shrinks
 *       it; scrolling right in the bottom band grows the time range, left
 *       shrinks it (a vertical delta there falls back to the up-grows
 *       mapping). The event is accepted when handled by a band, left to the
 *       default widget handling otherwise or on a zero delta.
 */
void WorkoutView::wheelEvent (QWheelEvent *event)
{
  const auto delta{ event->angleDelta () };
  const QPointF position{ event->position () };

  if (isLeftEdgeBand (position))
    {
      // Left edge band: the power axis runs vertically, so vertical
      // scrolling drives it — up grows the visible range, down shrinks it.
      if (delta.y () > 0)
        {
          increasePowerAxisRange ();
          event->accept ();
          return;
        }
      if (delta.y () < 0)
        {
          decreasePowerAxisRange ();
          event->accept ();
          return;
        }
    }
  else if (isBottomEdgeBand (position))
    {
      // Bottom edge band: the time axis runs horizontally. Horizontal
      // scrolling maps onto it directly; a plain wheel only delivers
      // vertical deltas, which fall back to the same up-grows mapping.
      const int effectiveDelta{ delta.x () != 0 ? delta.x () : delta.y () };
      if (effectiveDelta > 0)
        {
          increaseTimeAxisRange ();
          event->accept ();
          return;
        }
      if (effectiveDelta < 0)
        {
          decreaseTimeAxisRange ();
          event->accept ();
          return;
        }
    }

  // Outside the edge bands, or a zero delta: leave the event to the
  // default handling.
  QWidget::wheelEvent (event);
}

/**
 * @brief Chains to the base resize handling and re-lays the range buttons.
 *
 * @param event The resize event.
 * @post The widget is resized and the axis-range buttons are repositioned
 *       to anchor to the new plot geometry.
 */
void WorkoutView::resizeEvent (QResizeEvent *event)
{
  QWidget::resizeEvent (event);
  layoutAxisRangeButtons ();
}

/**
 * @brief Draws every interval of the current workout as filled rectangles.
 *
 * @param painter The painter to draw with; its pen and brush are set per
 *        interval.
 * @pre m_workout may be nullptr, in which case nothing is drawn.
 * @post Each sub-interval is drawn at its cumulative start position with its
 *       power-zone colour (P1 default when the intensity carries no zone);
 *       the selected sub-interval gets a thick white pen. Repeat brackets
 *       are drawn per interval row via drawRepeats. An intensity whose zone
 *       lies outside P1..P7 terminates the program.
 */
void WorkoutView::paintIntervals (QPainter &painter)
{
  double xStart = 0;
  const auto *selected{ selectedInterval () };
  if (m_workout == nullptr)
    {
      return;
    }
  const auto intervals{ m_workout->getIntervals () };
  for (const auto &interval : intervals)
    {
      const double parentStart = xStart;
      std::vector<double> endPositions;
      std::ptrdiff_t block{ 0 };
      auto blocks{ calculateBlockEnds (interval.getRepeats ()) };

      for (const auto &subInterval : interval)
        {
          const double minutes = intervalDuration (subInterval);
          const double watt = intervalIntensity (subInterval);
          QColor fill{ defaultZoneColor (Workouts::PWZ::P1) };
          if (const auto pwZone{
                  subInterval.getIntensity ().getPowerZone (Level::Low),
              };
              pwZone)
            {
              const auto zone{ static_cast<qsizetype> (*pwZone) };
              if (zone < 1 || zone > powerZoneCount)
                {
                  std::terminate ();
                }
              fill = m_zoneColors.getZoneColor (
                  static_cast<Workouts::PWZ> (zone));
            }
          const double x0 = getX (xStart);
          const double x1 = getX (xStart + minutes);
          const double yTop = getY (watt);
          const bool isSelected
              = selected != nullptr && &subInterval == selected;
          setIntervalPen (painter, isSelected);
          painter.setBrush (fill);
          painter.drawRect (QRectF (x0, yTop, x1 - x0, getY (0) - yTop));
          paintIntensityBand (painter, subInterval, isSelected, x0, x1);
          xStart += minutes;
          if (isEndOfBlock (blocks, ++block))
            {
              endPositions.emplace_back (xStart);
            }
        }
      drawRepeats (painter, &interval, parentStart, endPositions, m_margin);
    }
}

/**
 * @brief Expands a repeat structure into the sequence lengths closing each
 *        nested repeat level.
 *
 * @param repeats The repeat nesting of an interval; each entry expands the
 *        previous total by times copies of one plus the repeat span.
 * @return The cumulative sub-interval counts after each repeat level, in
 *        nesting order; empty when @p repeats is empty.
 */
std::vector<std::ptrdiff_t>
WorkoutView::calculateBlockEnds (const Repeats &repeats)
{
  std::vector<std::ptrdiff_t> blocks{};
  blocks.reserve (repeats.size ());

  std::ptrdiff_t previousTotalSequenceLength{ 0 };

  for (Repeat const &repeat : repeats)
    {
      const std::ptrdiff_t blockLength = 1 + repeat.end - repeat.begin;

      previousTotalSequenceLength
          = repeat.times * (previousTotalSequenceLength + blockLength);

      blocks.emplace_back (previousTotalSequenceLength);
    }

  return blocks;
}

/**
 * @brief Tests whether a sequence position ends one of the repeat blocks.
 *
 * @param blocks The block-end positions from calculateBlockEnds.
 * @param currentBlock The 1-based sequence position to test.
 * @return true when @p currentBlock matches a block end, i.e. the position
 *         closes a repeat group; false otherwise.
 */
bool WorkoutView::isEndOfBlock (std::span<std::ptrdiff_t> blocks,
                                std::ptrdiff_t currentBlock)
{
  return std::ranges::any_of (blocks, [currentBlock] (std::ptrdiff_t block)
                                { return block == currentBlock; });
}

/**
 * @brief Finds the sub-interval whose drawn rectangle contains a position.
 *
 * @param pos The cursor position in widget coordinates.
 * @return The interval whose rectangle (from its cumulative start to the
 *         next sub-interval, from the higher of its low and high targets
 *         down to the baseline — the drawn band included) contains @p pos,
 *         or nullptr when the position misses every interval or no workout
 *         is set.
 */
const Interval *WorkoutView::intervalAt (const QPointF &pos) const
{
  if (m_workout == nullptr)
    {
      return nullptr;
    }
  double xStart = 0;
  const auto intervals{ m_workout->getIntervals () };
  for (const auto &interval : intervals)
    {
      for (const auto &subInterval : interval)
        {
          const double minutes = intervalDuration (subInterval);
          const double x0 = getX (xStart);
          const double x1 = getX (xStart + minutes);
          // The hit area covers the drawn band: the higher of the low and
          // high targets, so clicks above the base rectangle still select.
          const double topWatts
              = std::max (intervalIntensity (subInterval),
                          intervalIntensity (subInterval, Level::High));
          const double y0 = getY (topWatts);
          const double y1 = getY (0);

          if ((pos.x () >= x0 && pos.x () < x1)
              && (pos.y () >= y0 && pos.y () <= y1))
            {
              return &subInterval;
            }
          xStart += minutes;
        }
    }
  return nullptr;
}

/**
 * @brief Resolves the currently selected sub-interval.
 *
 * @return The sub-interval at m_selectedPath, or nullptr when no workout is
 *         set, the path is empty, or the path no longer resolves.
 */
const Interval *WorkoutView::selectedInterval () const
{
  if (m_workout == nullptr || m_selectedPath.empty ())
    {
      return nullptr;
    }
  const auto selected{ m_workout->intervalAt (m_selectedPath) };
  return selected ? selected.value () : nullptr;
}

/**
 * @brief Drops the selection when it no longer resolves.
 *
 * @post When the selection path is set but resolves to nothing, the path is
 *       cleared and the selection signal is emitted with nullptr. Does
 *       nothing when the selection is empty or still valid.
 */
void WorkoutView::revalidateSelection ()
{
  if (!m_selectedPath.empty () && selectedInterval () == nullptr)
    {
      m_selectedPath.clear ();
      m_intervalSelected.emitSignal (nullptr);
    }
}

/**
 * @brief Builds the root-to-interval index path of a sub-interval.
 *
 * @param target The sub-interval to locate; may be nullptr.
 * @return The index path from the top-level interval rows down to @p target,
 *         empty when the workout or @p target is null or @p target is not
 *         part of the workout.
 */
std::vector<std::size_t>
WorkoutView::pathOfInterval (const Interval *target) const
{
  if (m_workout == nullptr || target == nullptr)
    {
      return {};
    }
  const auto intervals{ m_workout->getIntervals () };
  for (std::size_t row{ 0 }; row < intervals.size (); ++row)
    {
      std::vector<std::size_t> path{ row };
      const auto &interval
          = *std::next (intervals.begin (), static_cast<std::ptrdiff_t> (row));
      if (findIntervalPath (interval, target, path))
        {
          return path;
        }
    }
  return {};
}

/**
 * @brief Depth-first search appending the path from interval down to target.
 *
 * @param interval The subtree root to search.
 * @param target The sub-interval to find.
 * @param path On success, holds the indices from @p interval's parent chain
 *        down to @p target; on a failed branch the pushed index is popped
 *        again, so @p path only carries the live search stack.
 * @return true when @p target is @p interval itself or inside its subtree,
 *         with @p path then holding the full path; false when it is not
 *         found and @p path is back to its incoming state.
 */
bool WorkoutView::findIntervalPath (const Interval &interval,
                                    const Interval *target,
                                    std::vector<std::size_t> &path) const
{
  if (&interval == target)
    {
      return true;
    }
  const auto &children{ interval.getSubIntervals () };
  for (std::size_t index{ 0 }; index < children.size (); ++index)
    {
      path.push_back (index);
      if (findIntervalPath (children.at (index), target, path))
        {
          return true;
        }
      path.pop_back ();
    }
  return false;
}

/**
 * @brief The interval's duration in minutes.
 *
 * @param interval The interval to measure.
 * @return Its duration converted from the model's seconds to minutes.
 */
double WorkoutView::intervalDuration (const Interval &interval)
{
  return static_cast<double> (interval.getDuration ().count ())
         / secondsPerMinute;
}

/**
 * @brief The interval's intensity in watts at a target level.
 *
 * @param interval The interval to measure.
 * @param level The target level to convert; defaults to Low in the call sites.
 * @return Its watt intensity at @p level; 0.0 when FTP is unset or the
 *         conversion is unsupported, so plotting draws at zero height
 *         instead of crashing.
 */
double WorkoutView::intervalIntensity (const Interval &interval,
                                       Workouts::Level level)
{
  if (const auto watts{ interval.getIntensity ().getWatts (level) }; watts)
    {
      return static_cast<double> (*watts);
    }
  // FTP unset or unsupported conversion: draw at zero height instead of
  // crashing.
  return 0.0;
}

/**
 * @brief Splits a low-to-high watt band into its power-zone slices.
 *
 * @param lowWatts The band's lower bound in watts.
 * @param highWatts The band's upper bound in watts.
 * @param ftp The FTP the zone boundaries scale with.
 * @return One slice per crossed power zone, from the band's lower to its
 *         upper bound: every slice spans from the band's lower bound or the
 *         previous zone's upper bound to the band's upper bound or the zone's
 *         upper bound. Zone 7 (> 150 %FTP) has no upper bound, so its slice
 *         reaches the band's upper bound. The bounds are ordered internally,
 *         so swapped inputs yield the same slices; the result is empty
 *         without an FTP or an empty band.
 */
std::vector<IntensityBandSegment>
WorkoutView::calculateIntensityBandSegments (double lowWatts, double highWatts,
                                             double ftp)
{
  std::vector<IntensityBandSegment> segments{};
  if (ftp <= 0.0)
    {
      return segments;
    }
  const double bandLow{ std::min (lowWatts, highWatts) };
  const double bandHigh{ std::max (lowWatts, highWatts) };
  if (bandHigh <= bandLow)
    {
      return segments;
    }
  const std::array<Workouts::PWZ, Colors::powerZoneCount> zones{
    Workouts::PWZ::P1, Workouts::PWZ::P2, Workouts::PWZ::P3, Workouts::PWZ::P4,
    Workouts::PWZ::P5, Workouts::PWZ::P6, Workouts::PWZ::P7,
  };
  double previousUpperWatts{ 0.0 };
  for (const auto zone : zones)
    {
      // Zone 7 is open-ended above 150 %FTP: its slice reaches the band's
      // upper bound instead of the 254 % table value.
      const double upperWatts
          = zone == Workouts::PWZ::P7 ? bandHigh : zoneUpperWatts (zone, ftp);
      const double fromWatts{ std::max (bandLow, previousUpperWatts) };
      const double toWatts{ std::min (bandHigh, upperWatts) };
      if (toWatts > fromWatts)
        {
          segments.push_back (
              IntensityBandSegment{ zone, fromWatts, toWatts });
        }
      previousUpperWatts = upperWatts;
    }
  return segments;
}

/**
 * @brief Draws the low-to-high band of one interval.
 *
 * @param painter The painter to draw with.
 * @param subInterval The interval whose band is drawn.
 * @param selected Whether the interval is selected.
 * @param xLeft Left edge of the interval's column in widget coordinates.
 * @param xRight Right edge of the interval's column in widget coordinates.
 * @post Each crossed power zone renders as a translucent slice of its zone
 *       color between the low and high targets, and the whole band is
 *       outlined with the interval's selection pen. Heart-rate intensities,
 *       equal targets, a missing watt conversion, a missing FTP and an empty
 *       band draw nothing.
 */
void WorkoutView::paintIntensityBand (QPainter &painter,
                                      const Interval &subInterval,
                                      bool selected, double xLeft,
                                      double xRight)
{
  const auto &intensity{ subInterval.getIntensity () };
  // Heart-rate intensities have no power-zone band: their unit values start
  // at the library's heart-rate offset.
  if (std::to_underlying (intensity.getType ()) >= heartRateOffset)
    {
      return;
    }
  // Equal targets are a single value: there is no band between them.
  if (intensity.getTarget (Level::Low) == intensity.getTarget (Level::High))
    {
      return;
    }
  const auto lowWatts{ intensity.getWatts (Level::Low) };
  const auto highWatts{ intensity.getWatts (Level::High) };
  if (!lowWatts || !highWatts)
    {
      return;
    }
  const auto ftp
      = static_cast<double> (Workouts::TrainingData::instance ().getFtp ());
  if (ftp <= 0.0)
    {
      return;
    }
  const auto segments
      = calculateIntensityBandSegments (*lowWatts, *highWatts, ftp);
  if (segments.empty ())
    {
      return;
    }
  // Each crossed zone renders in its own color, translucent over the plot
  // background, so the band stays readable against the solid base.
  for (const auto &segment : segments)
    {
      QColor fill{ m_zoneColors.getZoneColor (segment.zone) };
      fill.setAlpha (bandFillAlpha);
      painter.setBrush (fill);
      painter.setPen (Qt::NoPen);
      painter.drawRect (
          QRectF (xLeft, getY (segment.toWatts), xRight - xLeft,
                  getY (segment.fromWatts) - getY (segment.toWatts)));
    }
  // The whole band is outlined with the interval's selection pen.
  const double bandTopY{ getY (static_cast<double> (*highWatts)) };
  const double bandBottomY{ getY (static_cast<double> (*lowWatts)) };
  painter.setBrush (Qt::NoBrush);
  setIntervalPen (painter, selected);
  painter.drawRect (
      QRectF (xLeft, bandTopY, xRight - xLeft, bandBottomY - bandTopY));
}

/**
 * @brief Sets an interval rectangle's pen.
 *
 * @param painter The painter to set the pen on.
 * @param selected Whether the interval is selected.
 * @post A thick white pen for the selected interval, the light-gray default
 *       otherwise.
 */
void WorkoutView::setIntervalPen (QPainter &painter, bool selected)
{
  if (selected)
    {
      QPen pen (Qt::white);
      pen.setWidth (selectedPenWidth);
      painter.setPen (pen);
    }
  else
    {
      painter.setPen (Qt::lightGray);
    }
}

/**
 * @brief Draws one rounded repeat bracket with dashed drop lines and the
 *        repeat count.
 *
 * @param painter The painter to draw with; pen and brush are set here.
 * @param start Start of the bracketed span in minutes.
 * @param end End of the bracketed span in minutes.
 * @param bracketY Widget y coordinate of the bracket line.
 * @param times The repeat count shown above the bracket.
 * @post A rounded bracket from start to end at bracketY, dashed lines from
 *       its ends down to the axis baseline, and an "x<times>" label centred
 *       above it are drawn.
 */
void WorkoutView::drawRepeatBracket (QPainter &painter, double start,
                                     double end, double bracketY,
                                     unsigned int times) const
{
  const double x0 = getX (start);
  const double x1 = getX (end);
  const double center = (x0 + x1) / 2.0;

  constexpr double radius = 6.0;
  constexpr double tickHeight = 5.0;

  QPainterPath path;

  // Start at the bottom of the left bracket.
  path.moveTo (x0, bracketY + tickHeight);

  // Rounded left corner.
  path.quadTo (x0, bracketY, x0 + radius, bracketY);

  // Horizontal first top.
  path.lineTo (center - radius, bracketY);

  // first corner up
  path.quadTo (center, bracketY, center, bracketY - radius);
  // corner down
  path.quadTo (center, bracketY, center + radius, bracketY);

  // Horizontal second top.
  path.lineTo (x1 - radius, bracketY);

  // Rounded right corner.
  path.quadTo (x1, bracketY, x1, bracketY + tickHeight);

  painter.setPen (Qt::gray);
  painter.setBrush (Qt::NoBrush);
  painter.drawPath (path);

  // Add dashed lines
  painter.setPen (QPen (Qt::gray, 1, Qt::DashLine));
  painter.drawLine (QPointF (x0, getY (0)), QPointF (x0, bracketY + radius));
  painter.drawLine (QPointF (x1, getY (0)), QPointF (x1, bracketY + radius));

  // Repeat count above the bracket.
  painter.drawText (QRectF (x0, bracketY - repeatCountAboveOffset, x1 - x0,
                            labelStripHeight),
                    Qt::AlignCenter, QString ("x%1").arg (times));
}

/**
 * @brief Draws the repeat brackets of one interval row.
 *
 * @param painter The painter to draw with.
 * @param interval The interval whose repeats are drawn; must be non-null.
 * @param parentStart Start of the interval row in minutes.
 * @param endPositions Cumulative x positions closing each repeat block, in
 *        ascending order.
 * @param repeatY Widget y coordinate of the first bracket row; each row
 *        steps down by repeatRowSpacing.
 * @post One bracket per repeat block is drawn, including the ghost copies
 *       for the nested previous repeat counts, each row offset downward.
 */
void WorkoutView::drawRepeats (QPainter &painter, const Interval *interval,
                               double parentStart,
                               std::span<double> endPositions,
                               double repeatY) const
{
  const auto subIntervals = interval->getSubIntervals ();
  const auto &repeats = interval->getRepeats ();

  for (auto repeatEnd = endPositions.rbegin ();
       repeatEnd != endPositions.rend (); ++repeatEnd)
    {
      const auto repeatIndex
          = std::distance (repeatEnd, endPositions.rend ()) - 1;

      // repeatIndex is a non-negative step index; compare it as size_type so
      // the bounds check against repeats.size() stays unsigned.
      if (static_cast<std::size_t> (repeatIndex + 1) < repeats.size ()
          && !repeats.empty ())
        {
          const auto previousTimes = repeats.at (repeatIndex + 1).times;
          for (std::uint32_t index = 1; index < previousTimes; ++index)
            {
              const double previousWidth
                  = (*(repeatEnd - 1) - parentStart) / previousTimes;
              const double width = *repeatEnd - parentStart;
              const double start = parentStart + (index * previousWidth);
              const double end = start + width;
              drawRepeatBracket (painter, start, end, repeatY,
                                 repeats.at (repeatIndex).times);
            }
        }
      drawRepeatBracket (painter, parentStart, *repeatEnd, repeatY,
                         repeats.at (repeatIndex).times);
      repeatY += repeatRowSpacing;
    }
}

// --- Axis range controls ---

/**
 * @brief Builds the axis-range buttons and lays them out.
 *
 * @pre Called during construction, before the widget is shown.
 * @post The four range buttons and the reset button exist with their object
 *       names, blend-in styling, and click slots wired; the sign buttons
 *       carry a deterministic size; they are laid out and state-enabled for
 *       the current axis ranges.
 */
void WorkoutView::createAxisRangeButtons ()
{
  const auto addAxisRangeButton
      = [this] (const char *objectName, const QString &text,
                void (WorkoutView::*slot) ()) -> QToolButton *
    {
      auto *button{ getQtObjectPtr<QToolButton> (this) };
      button->setObjectName (objectName);
      button->setText (text);
      styleAxisRangeButton (*button);
      QObject::connect (button, &QToolButton::clicked, this, slot);
      return button;
    };
  m_decreasePowerRangeButton
      = addAxisRangeButton ("decreasePowerRangeButton", QStringLiteral ("-"),
                            &WorkoutView::decreasePowerAxisRange);
  m_increasePowerRangeButton
      = addAxisRangeButton ("increasePowerRangeButton", QStringLiteral ("+"),
                            &WorkoutView::increasePowerAxisRange);
  m_decreaseTimeRangeButton
      = addAxisRangeButton ("decreaseTimeRangeButton", QStringLiteral ("-"),
                            &WorkoutView::decreaseTimeAxisRange);
  m_increaseTimeRangeButton
      = addAxisRangeButton ("increaseTimeRangeButton", QStringLiteral ("+"),
                            &WorkoutView::increaseTimeAxisRange);
  m_resetAxisRangesButton = addAxisRangeButton (
      "resetAxisRangesButton", tr ("Reset"), &WorkoutView::resetAxisRanges);
  // The sign buttons get a deterministic size instead of the style's size
  // hint: the centred power row must stay inside the caption's span whatever
  // the platform's font metrics are. The reset button keeps its natural size
  // - it sits in the corner, outside any row constraint.
  const std::array<QToolButton *const, 4> signButtons{
    m_decreasePowerRangeButton,
    m_increasePowerRangeButton,
    m_decreaseTimeRangeButton,
    m_increaseTimeRangeButton,
  };
  for (auto *button : signButtons)
    {
      sizeSignAxisRangeButton (*button);
    }
  layoutAxisRangeButtons ();
  updateAxisRangeButtonStates ();
}

/**
 * @brief Styles a range button to blend into the plot.
 *
 * @param button The button to restyle: the view's background colour with
 *        black text instead of the theme's chrome colours.
 * @post @p button carries the plot-blending palette (white button, black
 *       button text).
 */
void WorkoutView::styleAxisRangeButton (QToolButton &button)
{
  QPalette palette{ button.palette () };
  palette.setColor (QPalette::Button, QColor (Qt::white));
  palette.setColor (QPalette::ButtonText, QColor (Qt::black));
  button.setPalette (palette);
}

/**
 * @brief Deterministic width of a sign range button from its font metrics.
 *
 * @param button The sign button (+/-) whose label is measured.
 * @return The label advance plus twice the shared padding, capped at
 *         maxSignButtonWidth so a two-button row fits the power caption's
 *         centring span whatever the platform's font metrics are.
 */
int WorkoutView::signAxisRangeButtonWidth (const QToolButton &button)
{
  const auto metrics{ button.fontMetrics () };
  const int labelWidth{ metrics.horizontalAdvance (button.text ()) };
  return qMin (labelWidth + (2 * axisButtonPadding), maxSignButtonWidth);
}

/**
 * @brief Sizes a sign range button deterministically from its font metrics.
 *
 * @param button The sign button (+/-) to size.
 * @post @p button has a fixed size: signAxisRangeButtonWidth() wide - so the
 *       two-button row stays inside the power caption's centring span on
 *       every platform - and its natural size-hint height tall.
 */
void WorkoutView::sizeSignAxisRangeButton (QToolButton &button)
{
  button.setFixedSize (signAxisRangeButtonWidth (button),
                       button.sizeHint ().height ());
}

/**
 * @brief Positions the range buttons beside their axis captions.
 *
 * @pre The buttons must already exist; runs on construction and on every
 *       resize because the placements anchor to the plot geometry.
 * @post The power buttons are centred above the power caption with one
 *       spacing of gap, the time buttons sit right of the time caption flush
 *       with the plot's right edge inside the bottom edge band, and the reset
 *       button is inset in the bottom-left corner by the shared spacing. The
 *       sign buttons' deterministic sizing keeps the centred power row within
 *       the caption's span; both rows are still clamped inside the widget for
 *       windows too narrow to hold them.
 */
void WorkoutView::layoutAxisRangeButtons ()
{
  // Power buttons: centred above the power caption with one spacing of
  // gap to it, clamped to the widget's left edge as a safety net for
  // windows too narrow to hold the row.
  const auto powerCaption{ powerAxisCaptionRect () };
  const std::array<QToolButton *const, 2> powerRow{
    m_decreasePowerRangeButton,
    m_increasePowerRangeButton,
  };
  layoutButtonRow (
      powerRow,
      qMax (0, qRound (powerCaption.center ().x ()
                       - (buttonRowWidth (powerRow) / rowCenterDivisor))),
      qMax (0, m_margin - axisRangeSpacing
                   - powerRow.front ()->sizeHint ().height ()));

  // Time buttons: flush with the plot's right edge inside the bottom edge
  // band, to the right of the time caption; keep the row inside the widget
  // when the window is too narrow.
  const std::array<QToolButton *const, 2> timeRow{
    m_decreaseTimeRangeButton,
    m_increaseTimeRangeButton,
  };
  layoutButtonRow (
      timeRow,
      qMax (0, static_cast<int> (plotArea ().right ())
                   - buttonRowWidth (timeRow)),
      qMin (static_cast<int> (plotArea ().bottom ()) + minutesLabelBelowOffset,
            height () - timeRow.front ()->sizeHint ().height ()));

  // Reset button: inset in the bottom-left corner by the shared spacing.
  const auto resetHint{ m_resetAxisRangesButton->sizeHint () };
  m_resetAxisRangesButton->setGeometry (
      axisRangeSpacing, height () - resetHint.height () - axisRangeSpacing,
      resetHint.width (), resetHint.height ());
}

/**
 * @brief Lays a row of buttons out horizontally from a start position.
 *
 * @param buttons The sign buttons to place, left to right.
 * @param startX Widget x coordinate of the first button's left edge.
 * @param startY Widget y coordinate of the row's top edge.
 * @post Each button is placed at its deterministic width and its natural
 *       height at the running x position, spaced by the shared axis-range
 *       spacing.
 */
void WorkoutView::layoutButtonRow (std::span<QToolButton *const> buttons,
                                   int startX, int startY)
{
  int buttonX{ startX };
  for (auto *button : buttons)
    {
      const int buttonWidth{ signAxisRangeButtonWidth (*button) };
      button->setGeometry (buttonX, startY, buttonWidth,
                           button->sizeHint ().height ());
      buttonX += buttonWidth + axisRangeSpacing;
    }
}

/**
 * @brief Total width of a horizontal button row including the spacing.
 *
 * @param buttons The sign buttons of the row.
 * @return The sum of the buttons' deterministic widths plus
 *         axisRangeSpacing between consecutive buttons.
 */
int WorkoutView::buttonRowWidth (std::span<QToolButton *const> buttons)
{
  int total{ 0 };
  for (const auto *button : buttons)
    {
      total += signAxisRangeButtonWidth (*button);
    }
  return total + (axisRangeSpacing * (static_cast<int> (buttons.size ()) - 1));
}

/**
 * @brief Enables or disables the range buttons at the axis limits.
 *
 * @post The grow buttons are enabled below their ceiling and the shrink
 *       buttons enabled above their floor, matching the current ranges:
 *       growing cannot widen the range at the ceiling, shrinking cannot
 *       narrow it at the floor any further.
 */
void WorkoutView::updateAxisRangeButtonStates ()
{
  m_increasePowerRangeButton->setEnabled (m_maxPower < maximumPowerRange);
  m_decreasePowerRangeButton->setEnabled (m_maxPower > minimumPowerRange);
  m_increaseTimeRangeButton->setEnabled (m_maxDuration < maximumTimeRange);
  m_decreaseTimeRangeButton->setEnabled (m_maxDuration > minimumTimeRange);
}

/**
 * @brief Shared follow-up for every axis-range change.
 *
 * @post The button states reflect the new limits and a repaint is
 *       scheduled.
 */
void WorkoutView::refreshAxisRanges ()
{
  updateAxisRangeButtonStates ();
  update ();
}

/**
 * @brief Tests whether a position lies in the left watt-label band.
 *
 * @param position The widget coordinate to test.
 * @return true when the position is left of the plot frame; wheel scrolling
 *         there adjusts the power axis range.
 */
bool WorkoutView::isLeftEdgeBand (const QPointF &position) const
{ return position.x () < plotArea ().left (); }

/**
 * @brief Tests whether a position lies in the bottom minute-label band.
 *
 * @param position The widget coordinate to test.
 * @return true when the position is at or below the plot frame; wheel
 *         scrolling there adjusts the time axis range.
 */
bool WorkoutView::isBottomEdgeBand (const QPointF &position) const
{ return position.y () >= plotArea ().bottom (); }

/**
 * @brief Test-only observability accessor: exposes WorkoutView's private
 *        repeat block-end calculation.
 *
 * @param repeats The repeat structure to expand.
 * @return The cumulative sequence lengths WorkoutView would compute for @p
 *         repeats; empty when @p repeats is empty.
 */
std::vector<std::ptrdiff_t>
WorkoutViewTests::testCalculateBlockEnds (const Workouts::Repeats &repeats)
{ return WorkoutView::calculateBlockEnds (repeats); }

/**
 * @brief Test-only observability accessor: the band's zone slices.
 *
 * @param lowWatts The band's lower bound in watts.
 * @param highWatts The band's upper bound in watts.
 * @param ftp The FTP the zone boundaries scale with.
 * @return The power-zone slices WorkoutView would compute for the band;
 *         empty without an FTP or an empty band.
 */
std::vector<IntensityBandSegment>
WorkoutViewTests::testIntensityBandSegments (double lowWatts, double highWatts,
                                             double ftp)
{
  return WorkoutView::calculateIntensityBandSegments (lowWatts, highWatts,
                                                      ftp);
}

/**
 * @brief Test-only observability accessor: the view's selected interval.
 *
 * @param view The view to observe.
 * @return The sub-interval selected in @p view, or nullptr when none is
 *         selected or the selection is stale.
 */
const Workouts::Interval *
WorkoutViewTests::selectedInterval (const WorkoutView &view)
{ return view.selectedInterval (); }

/**
 * @brief Test-only observability accessor: the raw selection path.
 *
 * @param view The view to observe.
 * @return The view's interval index path; empty when nothing is selected.
 */
std::vector<std::size_t>
WorkoutViewTests::selectedPath (const WorkoutView &view)
{ return view.m_selectedPath; }

/**
 * @brief Test-only observability accessor: the power axis maximum.
 *
 * @param view The view to observe.
 * @return The visible upper limit of the power axis in watts.
 */
double WorkoutViewTests::maxPowerOf (const WorkoutView &view)
{ return view.m_maxPower; }

/**
 * @brief Test-only observability accessor: the power caption rect.
 *
 * @param view The view to observe.
 * @return The rect of the "Watts" caption strip that the power buttons
 *         anchor to.
 */
QRectF WorkoutViewTests::powerAxisCaptionRect (const WorkoutView &view)
{ return view.powerAxisCaptionRect (); }

/**
 * @brief Test-only observability accessor: the time caption rect.
 *
 * @param view The view to observe.
 * @return The rect of the time-axis unit caption that the time buttons
 *         anchor to.
 */
QRectF WorkoutViewTests::timeAxisCaptionRect (const WorkoutView &view)
{ return view.timeAxisCaptionRect (); }

/**
 * @brief Test-only observability accessor: the time axis unit caption.
 *
 * @param view The view to observe.
 * @return "Minutes" or "Seconds", following the view's display unit.
 */
QString WorkoutViewTests::timeAxisCaptionOf (const WorkoutView &view)
{ return view.timeAxisCaption (); }

/**
 * @brief Test-only observability accessor: a formatted time tick label.
 *
 * @param view The view to observe.
 * @param minutes The tick position in minutes (the model unit).
 * @return The tick label as the view renders it, in the view's display unit.
 */
QString WorkoutViewTests::timeAxisTickLabelOf (const WorkoutView &view,
                                               double minutes)
{ return view.timeAxisTickLabel (minutes); }

/**
 * @brief Test-only observability accessor: the power tick spacing.
 *
 * @param view The view to observe.
 * @return The watt tick spacing of the power axis.
 */
double WorkoutViewTests::powerStepOf (const WorkoutView &view)
{ return view.m_powerStep; }

/**
 * @brief Test-only observability accessor: the time axis maximum.
 *
 * @param view The view to observe.
 * @return The visible upper limit of the time axis in minutes.
 */
double WorkoutViewTests::maxDurationOf (const WorkoutView &view)
{ return view.m_maxDuration; }

/**
 * @brief Test-only observability accessor: the duration tick spacing.
 *
 * @param view The view to observe.
 * @return The minute tick spacing of the time axis.
 */
double WorkoutViewTests::durationStepOf (const WorkoutView &view)
{ return view.m_durationStep; }
