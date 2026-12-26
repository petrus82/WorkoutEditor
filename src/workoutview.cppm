export module workoutview;
import std;
import Qt;
import signal;
import color;
import workoutmodel;
import workoutlib;
import qobjectptr;

using namespace Colors;
using namespace Workouts;

export class WorkoutView : public QWidget
{
  friend class WorkoutViewTests;

public:
  explicit WorkoutView (const Workout *workout, const ZoneColors &zoneColors,
                        QWidget *parent)
      : QWidget (parent), m_workout (workout), m_zoneColors (zoneColors)
  { createAxisRangeButtons (); }

  void setMaxPower (double watts)
  {
    m_maxPower = qMax (minimumAxisValue, watts);
    refreshAxisRanges ();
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
    refreshAxisRanges ();
  }

  void setDurationStep (double minutes)
  {
    m_durationStep = qMax (minimumAxisValue, minutes);
    update ();
  }

  // The time axis displays minutes or seconds; the caption and the tick
  // labels follow the unit. The model always keeps durations in seconds.
  void setTimeAxisInMinutes (bool inMinutes)
  {
    m_timeAxisInMinutes = inMinutes;
    update ();
  }

  // --- Axis range ---
  // Adjusting the axis range changes the visible range of one axis in fixed
  // steps (50 W on the power axis, 10 min on the time axis), clamped to the
  // range limits. Growing the range widens it, shrinking narrows it. A range
  // a setter placed outside the limits is never moved further out of them:
  // shrinking never widens a range at or below the floor, growing never
  // narrows a range at or above the ceiling.
  void increasePowerAxisRange ()
  {
    m_maxPower = std::max (
        m_maxPower, qMin (m_maxPower + powerRangeStep, maximumPowerRange));
    refreshAxisRanges ();
  }

  void decreasePowerAxisRange ()
  {
    m_maxPower = std::min (
        m_maxPower, qMax (m_maxPower - powerRangeStep, minimumPowerRange));
    refreshAxisRanges ();
  }

  void increaseTimeAxisRange ()
  {
    m_maxDuration = std::max (
        m_maxDuration, qMin (m_maxDuration + timeRangeStep, maximumTimeRange));
    refreshAxisRanges ();
  }

  void decreaseTimeAxisRange ()
  {
    m_maxDuration = std::min (
        m_maxDuration, qMax (m_maxDuration - timeRangeStep, minimumTimeRange));
    refreshAxisRanges ();
  }

  // Restores the default visible ranges of both axes.
  void resetAxisRanges ()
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

  // Rects of the axis captions drawn in paintEvent. The range buttons anchor
  // to them, so tests observe their placement through them.
  QRectF powerAxisCaptionRect () const
  {
    return QRectF (wattsLabelLeft, m_margin, m_margin - labelMarginGap,
                   labelStripHeight);
  }

  QRectF timeAxisCaptionRect () const
  {
    const QRectF rect = plotArea ();
    const double rightEdge
        = rect.right () - timeAxisButtonRowWidth () - axisRangeSpacing;
    return QRectF (qMax (0.0, rightEdge - minutesLabelWidth),
                   rect.bottom () + minutesLabelBelowOffset, minutesLabelWidth,
                   m_margin - minutesLabelMarginGap);
  }

  // Width of the time button row the time caption anchors to.
  int timeAxisButtonRowWidth () const
  {
    const std::array<QToolButton *const, 2> timeRow{
      m_decreaseTimeRangeButton,
      m_increaseTimeRangeButton,
    };
    return buttonRowWidth (timeRow);
  }

  QString timeAxisCaption () const
  { return m_timeAxisInMinutes ? tr ("Minutes") : tr ("Seconds"); }

  QString timeAxisTickLabel (double minutes) const
  {
    const double displayedValue
        = m_timeAxisInMinutes ? minutes : minutes * secondsPerMinute;
    return QString::number (static_cast<int> (displayedValue));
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
            Qt::AlignHCenter | Qt::AlignTop, timeAxisTickLabel (minute));
      }

    // Add unit labels
    painter.setFont (m_titleFont);
    painter.drawText (powerAxisCaptionRect (),
                      Qt::AlignRight | Qt::AlignVCenter, QString ("Watts"));
    painter.drawText (timeAxisCaptionRect (), Qt::AlignRight | Qt::AlignTop,
                      timeAxisCaption ());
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

  void resizeEvent (QResizeEvent *event) override
  {
    QWidget::resizeEvent (event);
    layoutAxisRangeButtons ();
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

  // --- Axis range controls ---

  // Builds the explicit range controls beside their axis captions: the
  // power buttons above the power caption, the time buttons right of the
  // time caption inside the bottom edge band, and a reset button restoring
  // the default ranges at the bottom-left corner.
  void createAxisRangeButtons ()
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
    layoutAxisRangeButtons ();
    updateAxisRangeButtonStates ();
  }

  // Styles a range button to blend into the plot: the view's background
  // colour with black text instead of the theme's chrome colours.
  static void styleAxisRangeButton (QToolButton &button)
  {
    QPalette palette{ button.palette () };
    palette.setColor (QPalette::Button, QColor (Qt::white));
    palette.setColor (QPalette::ButtonText, QColor (Qt::black));
    button.setPalette (palette);
  }

  // Places the range controls beside their axis captions: the power buttons
  // centred above the power caption, the time buttons right of the time
  // caption flush with the plot's right edge inside the bottom edge band,
  // and the reset button inset in the bottom-left corner. All gaps share
  // one spacing. Runs on construction and on every resize because the
  // placements anchor to the plot geometry.
  void layoutAxisRangeButtons ()
  {
    // Power buttons: centred above the power caption with one spacing of
    // gap to it.
    const auto powerCaption{ powerAxisCaptionRect () };
    const std::array<QToolButton *const, 2> powerRow{
      m_decreasePowerRangeButton,
      m_increasePowerRangeButton,
    };
    layoutButtonRow (powerRow,
                     qRound (powerCaption.center ().x ()
                             - (buttonRowWidth (powerRow) / rowCenterDivisor)),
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
        qMin (static_cast<int> (plotArea ().bottom ())
                  + minutesLabelBelowOffset,
              height () - timeRow.front ()->sizeHint ().height ()));

    // Reset button: inset in the bottom-left corner by the shared spacing.
    const auto resetHint{ m_resetAxisRangesButton->sizeHint () };
    m_resetAxisRangesButton->setGeometry (
        axisRangeSpacing, height () - resetHint.height () - axisRangeSpacing,
        resetHint.width (), resetHint.height ());
  }

  // Lays a row of buttons out horizontally from (startX, startY), spacing
  // them by the shared axis-range spacing.
  static void layoutButtonRow (std::span<QToolButton *const> buttons,
                               int startX, int startY)
  {
    int buttonX{ startX };
    for (auto *button : buttons)
      {
        button->setGeometry (buttonX, startY, button->sizeHint ().width (),
                             button->sizeHint ().height ());
        buttonX += button->sizeHint ().width () + axisRangeSpacing;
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
           + (axisRangeSpacing * (static_cast<int> (buttons.size ()) - 1));
  }

  // Range buttons disable at the limits: growing cannot widen the range at
  // the ceiling, shrinking cannot narrow it at the floor any further.
  void updateAxisRangeButtonStates ()
  {
    m_increasePowerRangeButton->setEnabled (m_maxPower < maximumPowerRange);
    m_decreasePowerRangeButton->setEnabled (m_maxPower > minimumPowerRange);
    m_increaseTimeRangeButton->setEnabled (m_maxDuration < maximumTimeRange);
    m_decreaseTimeRangeButton->setEnabled (m_maxDuration > minimumTimeRange);
  }

  // Shared follow-up for every axis-range change: refreshes the button
  // states and schedules a repaint.
  void refreshAxisRanges ()
  {
    updateAxisRangeButtonStates ();
    update ();
  }

  // The edge bands are the margins between the plot frame's outermost lines
  // and the widget edges: the left band holds the watt labels, the bottom
  // band the minute labels. Wheel scrolling only adjusts the axis range
  // inside these bands.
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
  static constexpr int minutesLabelBelowOffset{ 20 };
  static constexpr int minutesLabelWidth{ 75 };
  static constexpr int minutesLabelMarginGap{ 20 };
  static constexpr int repeatCountAboveOffset{ 20 };
  static constexpr int repeatRowSpacing{ 25 };

  // Axis range: the step per action (wheel notch or button click) and the
  // limits the range clamps to.
  static constexpr double powerRangeStep{ 50.0 };
  static constexpr double timeRangeStep{ 10.0 };
  static constexpr double minimumPowerRange{ 100.0 };
  static constexpr double maximumPowerRange{ 1500.0 };
  static constexpr double minimumTimeRange{ 20.0 };
  static constexpr double maximumTimeRange{ 240.0 };
  // Spacing shared by the range controls: between buttons in a row, between
  // a caption and its buttons, and between the reset button and the widget
  // edges.
  static constexpr int axisRangeSpacing{ 6 };
  // Divides a button row width in half when centring the row on a caption.
  static constexpr double rowCenterDivisor{ 2.0 };

  const Workout *m_workout;
  // Non-owning wrapper: the reference is non-null by construction and never
  // reseated; the owner (e.g. MainWindowUI's m_appSettings member) outlives
  // it. A pointer would add a nullability concern that cannot occur.
  // NOLINTNEXTLINE(cppcoreguidelines-avoid-const-or-ref-data-members)
  const ZoneColors &m_zoneColors;

  std::vector<std::size_t> m_selectedPath;
  Signal<const Interval *> m_intervalSelected;
  double m_maxPower{ defaultMaxPower };
  double m_powerStep{ defaultPowerStep };
  double m_maxDuration{ defaultMaxDuration };
  double m_durationStep{ defaultDurationStep };
  bool m_timeAxisInMinutes{ true };
  // Explicit axis-range controls (created in the constructor).
  QToolButton *m_decreasePowerRangeButton{ nullptr };
  QToolButton *m_increasePowerRangeButton{ nullptr };
  QToolButton *m_decreaseTimeRangeButton{ nullptr };
  QToolButton *m_increaseTimeRangeButton{ nullptr };
  QToolButton *m_resetAxisRangesButton{ nullptr };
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

  static QRectF powerAxisCaptionRect (const WorkoutView &view)
  { return view.powerAxisCaptionRect (); }

  static QRectF timeAxisCaptionRect (const WorkoutView &view)
  { return view.timeAxisCaptionRect (); }

  static QString timeAxisCaptionOf (const WorkoutView &view)
  { return view.timeAxisCaption (); }

  static QString timeAxisTickLabelOf (const WorkoutView &view, double minutes)
  { return view.timeAxisTickLabel (minutes); }

  static double powerStepOf (const WorkoutView &view)
  { return view.m_powerStep; }

  static double maxDurationOf (const WorkoutView &view)
  { return view.m_maxDuration; }

  static double durationStepOf (const WorkoutView &view)
  { return view.m_durationStep; }
};
