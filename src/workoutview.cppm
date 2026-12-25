export module workoutview;
import std;
import Qt;
import signal;
import workoutcommon;
import workoutmodel;
import workoutlib;
import qobjectptr;

using namespace Colors;
using namespace Workouts;

export class WorkoutView : public QWidget
{
  friend class WorkoutViewTests;

public:
  explicit WorkoutView (const Workout *workout, QWidget *parent)
      : QWidget (parent), m_workout (workout)
  {
    // The colour list must cover every power zone exactly once; a mismatch
    // is a developer error, not a runtime condition.
    if (zoneColors.size () != powerZoneCount)
      {
        std::terminate ();
      }
    createZoomButtons ();
  }

  void setMaxPower (double watts)
  {
    m_maxPower = qMax (minimumAxisValue, watts);
    refreshAxisScale ();
  }

  void setPowerStep (double watts)
  {
    m_powerStep = qMax (minimumAxisValue, watts);
    update ();
  }

  void setMaxDuration (double minutes)
  {
    m_maxDuration = qMax (minimumAxisValue,
                          qRound (minutes / m_durationStep) * m_durationStep);
    refreshAxisScale ();
  }

  void setDurationStep (double minutes)
  {
    m_durationStep = qMax (minimumAxisValue, minutes);
    update ();
  }

  // --- Axis zoom ---
  // Zooming adjusts the visible range of one axis in fixed steps (50 W on
  // the power axis, 10 min on the time axis), clamped to the visible-range
  // limits. Zooming in shrinks the range, zooming out grows it. A range a
  // setter placed outside the limits is never moved further out of them:
  // zooming in never expands a range at or below the floor, zooming out
  // never shrinks a range at or above the ceiling.
  void zoomInPower ()
  {
    m_maxPower = std::min (
        m_maxPower, qMax (m_maxPower - powerZoomStep, minimumVisiblePower));
    refreshAxisScale ();
  }

  void zoomOutPower ()
  {
    m_maxPower = std::max (
        m_maxPower, qMin (m_maxPower + powerZoomStep, maximumVisiblePower));
    refreshAxisScale ();
  }

  void zoomInDuration ()
  {
    m_maxDuration
        = std::min (m_maxDuration, qMax (m_maxDuration - durationZoomStep,
                                         minimumVisibleDuration));
    refreshAxisScale ();
  }

  void zoomOutDuration ()
  {
    m_maxDuration
        = std::max (m_maxDuration, qMin (m_maxDuration + durationZoomStep,
                                         maximumVisibleDuration));
    refreshAxisScale ();
  }

  // Restores the default visible ranges of both axes.
  void resetAxisScale ()
  {
    setMaxPower (defaultMaxPower);
    setMaxDuration (defaultMaxDuration);
  }

  QRectF plotArea () const
  {
    return QRectF (m_margin, m_topAreaHeight,
                   width () - m_margin - plotRightPadding,
                   height () - m_margin - m_topAreaHeight);
  }

  double getX (double minutes) const
  {
    const QRectF rect = plotArea ();
    return rect.left () + (rect.width () * minutes / m_maxDuration);
  }

  double getY (double watts) const
  {
    const QRectF rect = plotArea ();
    return rect.bottom () - (rect.height () * watts / m_maxPower);
  }

  void reload (const Workout *workout)
  {
    if (m_workout != workout)
      {
        clearSelection ();
      }
    m_workout = workout;
    revalidateSelection ();
    QWidget::update ();
  }

  void clearSelection ()
  {
    if (m_selectedPath.empty ())
      {
        return;
      }
    m_selectedPath.clear ();
    m_intervalSelected.emitSignal (nullptr);
    update ();
  }

  // Emitted when the plot is clicked: the interval under the cursor, or
  // nullptr when the click misses. Consumers (the main window) connect to
  // this signal.
  Signal<const Interval *> &intervalSelected () { return m_intervalSelected; }

protected:
  void paintEvent (QPaintEvent *event) override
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
    for (int tick = 0; tick * m_powerStep <= m_maxPower + tickTolerance;
         ++tick)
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
            Qt::AlignHCenter | Qt::AlignTop, QString::number (int (minute)));
      }

    // Add unit labels
    painter.setFont (m_titleFont);

    painter.drawText (QRectF (wattsLabelLeft, m_margin,
                              m_margin - labelMarginGap, labelStripHeight),
                      Qt::AlignRight | Qt::AlignVCenter, QString ("Watts"));
    painter.drawText (
        QRectF (rect.left () + (rect.width () / 2) - minutesLabelOffset,
                rect.bottom () + minutesLabelBelowOffset, minutesLabelWidth,
                m_margin - minutesLabelMarginGap),
        Qt::AlignHCenter | Qt::AlignTop, QString ("Minutes"));
    painter.setFont (m_standardFont);

    paintIntervals (painter);
  }

  void mousePressEvent (QMouseEvent *event) override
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

  void wheelEvent (QWheelEvent *event) override
  {
    const auto delta{ event->angleDelta () };
    const QPointF position{ event->position () };

    if (isLeftEdgeBand (position))
      {
        // Left edge band: the power axis runs vertically, so vertical
        // scrolling drives it — up zooms in, down zooms out.
        if (delta.y () > 0)
          {
            zoomInPower ();
            event->accept ();
            return;
          }
        if (delta.y () < 0)
          {
            zoomOutPower ();
            event->accept ();
            return;
          }
      }
    else if (isBottomEdgeBand (position))
      {
        // Bottom edge band: the time axis runs horizontally. Horizontal
        // scrolling maps onto it directly; a plain wheel only delivers
        // vertical deltas, which fall back to the same up-zooms-in mapping.
        const int effectiveDelta{ delta.x () != 0 ? delta.x () : delta.y () };
        if (effectiveDelta > 0)
          {
            zoomInDuration ();
            event->accept ();
            return;
          }
        if (effectiveDelta < 0)
          {
            zoomOutDuration ();
            event->accept ();
            return;
          }
      }

    // Outside the edge bands, or a zero delta: leave the event to the
    // default handling.
    QWidget::wheelEvent (event);
  }

  void resizeEvent (QResizeEvent *event) override
  {
    QWidget::resizeEvent (event);
    layoutZoomButtons ();
  }

private:
  void paintIntervals (QPainter &painter)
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
            QColor fill{ zoneColors.first () };
            if (const auto pwZone{
                    subInterval.getIntensity ().getPowerZone (Level::Low),
                };
                pwZone)
              {
                const auto zone{ static_cast<qsizetype> (*pwZone) };
                if (zone < 1 || zone > zoneColors.size ())
                  {
                    std::terminate ();
                  }
                fill = zoneColors.at (zone - 1);
              }
            const double x0 = getX (xStart);
            const double x1 = getX (xStart + minutes);
            const double yTop = getY (watt);
            if (selected != nullptr && &subInterval == selected)
              {
                QPen pen (Qt::white);
                pen.setWidth (3);
                painter.setPen (pen);
              }
            else
              {
                painter.setPen (Qt::lightGray);
              }
            painter.setBrush (fill);
            painter.drawRect (QRectF (x0, yTop, x1 - x0, getY (0) - yTop));
            xStart += minutes;
            if (isEndOfBlock (blocks, ++block))
              {
                endPositions.emplace_back (xStart);
              }
          }
        drawRepeats (painter, &interval, parentStart, endPositions, m_margin);
      }
  }

  static std::vector<std::ptrdiff_t>
  calculateBlockEnds (const Repeats &repeats)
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

  static bool isEndOfBlock (std::span<std::ptrdiff_t> blocks,
                            std::ptrdiff_t currentBlock)
  {
    return std::ranges::any_of (blocks, [currentBlock] (std::ptrdiff_t block)
                                  { return block == currentBlock; });
  }

  const Interval *intervalAt (const QPointF &pos) const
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
            const double y0 = getY (intervalIntensity (subInterval));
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

  const Interval *selectedInterval () const
  {
    if (m_workout == nullptr || m_selectedPath.empty ())
      {
        return nullptr;
      }
    const auto selected{ m_workout->intervalAt (m_selectedPath) };
    return selected ? selected.value () : nullptr;
  }

  void revalidateSelection ()
  {
    if (!m_selectedPath.empty () && selectedInterval () == nullptr)
      {
        m_selectedPath.clear ();
        m_intervalSelected.emitSignal (nullptr);
      }
  }

  std::vector<std::size_t> pathOfInterval (const Interval *target) const
  {
    if (m_workout == nullptr || target == nullptr)
      {
        return {};
      }
    const auto intervals{ m_workout->getIntervals () };
    for (std::size_t row{ 0 }; row < intervals.size (); ++row)
      {
        std::vector<std::size_t> path{ row };
        const auto &interval = *std::next (intervals.begin (),
                                           static_cast<std::ptrdiff_t> (row));
        if (findIntervalPath (interval, target, path))
          {
            return path;
          }
      }
    return {};
  }

  bool findIntervalPath (const Interval &interval, const Interval *target,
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

  static double intervalDuration (const Interval &interval)
  {
    return static_cast<double> (interval.getDuration ().count ())
           / secondsPerMinute;
  }

  static double intervalIntensity (const Interval &interval)
  {
    if (const auto watts{ interval.getIntensity ().getWatts () }; watts)
      {
        return static_cast<double> (*watts);
      }
    // FTP unset or unsupported conversion: draw at zero height instead of
    // crashing.
    return 0.0;
  }

  void drawRepeatBracket (QPainter &painter, double start, double end,
                          double bracketY, unsigned int times) const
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

  void drawRepeats (QPainter &painter, const Interval *interval,
                    double parentStart, std::span<double> endPositions,
                    double repeatY) const
  {
    const auto subIntervals = interval->getSubIntervals ();
    const auto &repeats = interval->getRepeats ();

    for (auto repeatEnd = endPositions.rbegin ();
         repeatEnd != endPositions.rend (); ++repeatEnd)
      {
        const auto repeatIndex
            = std::distance (repeatEnd, endPositions.rend ()) - 1;

        if (repeatIndex + 1 < repeats.size () && !repeats.empty ())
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

  // --- Zoom controls ---

  // Builds the explicit zoom controls where their axis' wheel action
  // happens: the power buttons at the top-left corner, the duration buttons
  // at the bottom-right corner inside the bottom edge band, and a reset
  // button restoring the default ranges at the bottom-left corner.
  void createZoomButtons ()
  {
    const auto addZoomButton
        = [this] (const char *objectName, const QString &text,
                  void (WorkoutView::*slot) ()) -> QToolButton *
      {
        auto *button{ getQtObjectPtr<QToolButton> (this) };
        button->setObjectName (objectName);
        button->setText (text);
        QObject::connect (button, &QToolButton::clicked, this, slot);
        return button;
      };
    m_powerZoomOutButton = addZoomButton ("powerZoomOutButton", tr ("Power -"),
                                          &WorkoutView::zoomOutPower);
    m_powerZoomInButton = addZoomButton ("powerZoomInButton", tr ("Power +"),
                                         &WorkoutView::zoomInPower);
    m_durationZoomOutButton = addZoomButton (
        "durationZoomOutButton", tr ("Time -"), &WorkoutView::zoomOutDuration);
    m_durationZoomInButton = addZoomButton (
        "durationZoomInButton", tr ("Time +"), &WorkoutView::zoomInDuration);
    m_resetAxisScaleButton = addZoomButton (
        "resetAxisScaleButton", tr ("Reset"), &WorkoutView::resetAxisScale);
    layoutZoomButtons ();
    updateZoomButtonStates ();
  }

  // Places the zoom controls at the corners where their axis' wheel action
  // happens: the power buttons flush in the top-left corner, the duration
  // buttons flush in the bottom-right corner inside the bottom edge band,
  // and the reset button flush in the bottom-left corner. Runs on
  // construction and on every resize because the placements anchor to the
  // widget's edges.
  void layoutZoomButtons ()
  {
    // Power buttons: top-left corner, side by side.
    const std::array<QToolButton *, 2> powerRow{
      m_powerZoomOutButton,
      m_powerZoomInButton,
    };
    layoutButtonRow (powerRow, 0, 0);

    // Duration buttons: bottom-right corner inside the bottom edge band;
    // keep the row inside the widget when the window is too narrow.
    const std::array<QToolButton *, 2> durationRow{
      m_durationZoomOutButton,
      m_durationZoomInButton,
    };
    layoutButtonRow (durationRow,
                     qMax (width () - buttonRowWidth (durationRow), 0),
                     height () - durationRow.front ()->sizeHint ().height ());

    // Reset button: bottom-left corner.
    const auto resetHint{ m_resetAxisScaleButton->sizeHint () };
    m_resetAxisScaleButton->setGeometry (0, height () - resetHint.height (),
                                         resetHint.width (),
                                         resetHint.height ());
  }

  // Lays a row of buttons out horizontally from (startX, startY), spacing
  // them by zoomButtonSpacing.
  static void layoutButtonRow (std::span<QToolButton *const> buttons,
                               int startX, int startY)
  {
    int buttonX{ startX };
    for (auto *button : buttons)
      {
        button->setGeometry (buttonX, startY, button->sizeHint ().width (),
                             button->sizeHint ().height ());
        buttonX += button->sizeHint ().width () + zoomButtonSpacing;
      }
  }

  // Total width of a horizontal button row including the inter-button
  // spacing.
  static int buttonRowWidth (std::span<QToolButton *const> buttons)
  {
    int total{ 0 };
    for (const auto *button : buttons)
      {
        total += button->sizeHint ().width ();
      }
    return total
           + (zoomButtonSpacing * (static_cast<int> (buttons.size ()) - 1));
  }

  // Zoom buttons disable at the visible-range limits: zooming further in
  // that direction cannot change the axis any more.
  void updateZoomButtonStates ()
  {
    m_powerZoomInButton->setEnabled (m_maxPower > minimumVisiblePower);
    m_powerZoomOutButton->setEnabled (m_maxPower < maximumVisiblePower);
    m_durationZoomInButton->setEnabled (m_maxDuration
                                        > minimumVisibleDuration);
    m_durationZoomOutButton->setEnabled (m_maxDuration
                                         < maximumVisibleDuration);
  }

  // Shared follow-up for every axis-scale change: refreshes the zoom-button
  // states and schedules a repaint.
  void refreshAxisScale ()
  {
    updateZoomButtonStates ();
    update ();
  }

  // The edge bands are the margins between the plot frame's outermost lines
  // and the widget edges: the left band holds the watt labels, the bottom
  // band the minute labels. Wheel scrolling only zooms inside these bands.
  bool isLeftEdgeBand (const QPointF &position) const
  { return position.x () < plotArea ().left (); }

  bool isBottomEdgeBand (const QPointF &position) const
  { return position.y () >= plotArea ().bottom (); }

private:
  // Plot axis defaults (watts / minutes) and geometry (pixels).
  static constexpr double defaultMaxPower{ 500.0 };
  static constexpr double defaultPowerStep{ 50.0 };
  static constexpr double defaultMaxDuration{ 90.0 };
  static constexpr double defaultDurationStep{ 10.0 };
  static constexpr double minimumAxisValue{ 10.0 };
  // Guards the axis tick loops against floating-point accumulation drift.
  static constexpr double tickTolerance{ 0.5 };
  static constexpr double secondsPerMinute{ 60.0 };
  static constexpr int plotMargin{ 50 };
  static constexpr int topAreaHeight{ 100 };
  static constexpr int plotRightPadding{ 10 };
  static constexpr int labelStripHeight{ 16 };
  static constexpr int tickLabelTopOffset{ 8 };
  static constexpr int labelMarginGap{ 6 };
  static constexpr int wattsLabelLeft{ 10 };
  static constexpr int xAxisLabelWidth{ 50 };
  static constexpr int xAxisLabelBelowOffset{ 4 };
  static constexpr int xAxisLabelMarginGap{ 10 };
  static constexpr int minutesLabelOffset{ 50 };
  static constexpr int minutesLabelBelowOffset{ 20 };
  static constexpr int minutesLabelWidth{ 75 };
  static constexpr int minutesLabelMarginGap{ 20 };
  static constexpr int repeatCountAboveOffset{ 20 };
  static constexpr int repeatRowSpacing{ 25 };

  // Axis zoom: the visible-range step per action (wheel notch or button
  // click) and the limits the zoom clamps to.
  static constexpr double powerZoomStep{ 50.0 };
  static constexpr double durationZoomStep{ 10.0 };
  static constexpr double minimumVisiblePower{ 100.0 };
  static constexpr double maximumVisiblePower{ 1500.0 };
  static constexpr double minimumVisibleDuration{ 20.0 };
  static constexpr double maximumVisibleDuration{ 240.0 };
  static constexpr int zoomButtonSpacing{ 6 };

  const Workout *m_workout;

  std::vector<std::size_t> m_selectedPath;
  Signal<const Interval *> m_intervalSelected;
  double m_maxPower{ defaultMaxPower };
  double m_powerStep{ defaultPowerStep };
  double m_maxDuration{ defaultMaxDuration };
  double m_durationStep{ defaultDurationStep };
  // Explicit zoom controls (created in the constructor).
  QToolButton *m_powerZoomOutButton{ nullptr };
  QToolButton *m_powerZoomInButton{ nullptr };
  QToolButton *m_durationZoomOutButton{ nullptr };
  QToolButton *m_durationZoomInButton{ nullptr };
  QToolButton *m_resetAxisScaleButton{ nullptr };
  qint16 m_margin{ plotMargin };
  qint16 m_topAreaHeight{ topAreaHeight };
  const QFont m_titleFont{ "Adwaita Sans", 12 };
  const QFont m_standardFont{ "Adwaita Sans", 9 };
};

export class WorkoutViewTests
{
public:
  static std::vector<std::ptrdiff_t>
  testCalculateBlockEnds (const Workouts::Repeats &repeats)
  { return WorkoutView::calculateBlockEnds (repeats); }

  // Observability for the UI test registry: selection and plot axes are not
  // part of the public widget interface.
  static const Workouts::Interval *selectedInterval (const WorkoutView &view)
  { return view.selectedInterval (); }

  static std::vector<std::size_t> selectedPath (const WorkoutView &view)
  { return view.m_selectedPath; }

  static double maxPowerOf (const WorkoutView &view)
  { return view.m_maxPower; }

  static double powerStepOf (const WorkoutView &view)
  { return view.m_powerStep; }

  static double maxDurationOf (const WorkoutView &view)
  { return view.m_maxDuration; }

  static double durationStepOf (const WorkoutView &view)
  { return view.m_durationStep; }
};
