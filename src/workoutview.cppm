export module workoutview;
import std;
import Qt;
import signal;
import workoutcommon;
import workoutmodel;
import workoutlib;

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
  }

  void setMaxPower (double watts)
  {
    m_maxPower = qMax (10.0, watts);
    update ();
  }

  void setPowerStep (double watts)
  {
    m_powerStep = qMax (10.0, watts);
    update ();
  }

  void setMaxDuration (double minutes)
  {
    m_maxDuration
        = qMax (10.0, qRound (minutes / m_durationStep) * m_durationStep);
    update ();
  }

  void setDurationStep (double minutes)
  {
    m_durationStep = qMax (10.0, minutes);
    update ();
  }

  QRectF plotArea () const
  {
    return QRectF (m_margin, m_topAreaHeight, width () - m_margin - 10,
                   height () - m_margin - m_topAreaHeight);
  }

  double getX (double minutes) const
  {
    const QRectF rect = plotArea ();
    return rect.left () + rect.width () * minutes / m_maxDuration;
  }

  double getY (double watts) const
  {
    const QRectF rect = plotArea ();
    return rect.bottom () - rect.height () * watts / m_maxPower;
  }

  void reload (const Workout *workout)
  {
    m_workout = workout;
    QWidget::update ();
  }

  Signal<const Interval *> intervalSelected;

protected:
  void paintEvent (QPaintEvent *) override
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
    for (double watts = 0; watts <= m_maxPower + 0.5; watts += m_powerStep)
      {
        const double y = getY (watts);
        painter.drawLine (QPointF (rect.left (), y),
                          QPointF (rect.right (), y));
        painter.drawText (QRectF (0, y - 8, m_margin - 6, 16),
                          Qt::AlignRight | Qt::AlignVCenter,
                          QString::number (int (watts)));
      }

    // ---- x axis: minute ticks every durationStep() ----
    for (double minute = 0; minute <= m_maxDuration + 0.5;
         minute += m_durationStep)
      {
        const double x = getX (minute);
        painter.drawLine (QPointF (x, rect.top ()),
                          QPointF (x, rect.bottom ()));
        painter.drawText (
            QRectF (x - 25, rect.bottom () + 4, 50, m_margin - 10),
            Qt::AlignHCenter | Qt::AlignTop, QString::number (int (minute)));
      }

    // Add unit labels
    painter.setFont (m_titleFont);

    painter.drawText (QRectF (10, m_margin, m_margin - 6, 16),
                      Qt::AlignRight | Qt::AlignVCenter, QString ("Watts"));
    painter.drawText (QRectF (rect.left () + rect.width () / 2 - 50,
                              rect.bottom () + 20, 75, m_margin - 20),
                      Qt::AlignHCenter | Qt::AlignTop, QString ("Minutes"));
    painter.setFont (m_standardFont);

    // ---- intervals as filled boxes ----
    double xStart = 0;
    for (const auto &interval : *m_workout)
      {
        // Get position of parent and subIntervals to draw repeats
        // Position of the parent interval itself.
        const double parentStart = xStart;

        // end positions of each repeat block
        std::vector<double> endPositions;

        std::ptrdiff_t block{ 0 };
        auto blocks{ calculateBlockEnds (interval.getRepeats ()) };

        for (const auto &subInterval : interval)
          {
            double minutes = intervalDuration (subInterval);

            const double watt = intervalIntensity (subInterval);
            // A failed conversion (heart-rate unit or unset FTP) keeps the
            // zone-1 fallback; a zone outside the known range is a developer
            // error, because files with invalid zones are rejected at open.
            QColor fill{ zoneColors.first () };
            if (const auto pwZone{
                    subInterval.getIntensity ().getPowerZone (Level::Low) };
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
            if (m_selected != nullptr && subInterval == *m_selected)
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

            // Check if an end of a repeat block has been hit
            if (isEndOfBlock (blocks, ++block))
              {
                endPositions.emplace_back (xStart);
              }
          }
        drawRepeats (painter, &interval, parentStart, endPositions, m_margin);
      }
  }

  void mousePressEvent (QMouseEvent *event) override
  {
    auto *interval = intervalAt (event->position ());
    m_selected = (interval == m_selected) ? nullptr : interval;
    intervalSelected.emitSignal (m_selected);
    QWidget::mousePressEvent (event);
    update ();
  }

private:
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
    for (const auto &block : blocks)
      {
        if (block == currentBlock)
          {
            return true;
          }
      }
    return false;
  }
  const Interval *intervalAt (const QPointF &pos) const
  {
    if (!m_workout)
      return nullptr;
    double xStart = 0;
    for (const auto &interval : *m_workout)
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

  double intervalDuration (const Interval &interval) const
  { return interval.getDuration ().count () / 60.0; }

  double intervalIntensity (const Interval &interval) const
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
                          double y, int times) const
  {
    const double x0 = getX (start);
    const double x1 = getX (end);
    const double center = (x0 + x1) / 2.0;

    constexpr double radius = 6.0;
    constexpr double tickHeight = 5.0;

    QPainterPath path;

    // Start at the bottom of the left bracket.
    path.moveTo (x0, y + tickHeight);

    // Rounded left corner.
    path.quadTo (x0, y, x0 + radius, y);

    // Horizontal first top.
    path.lineTo (center - radius, y);

    // first corner up
    path.quadTo (center, y, center, y - radius);
    // corner down
    path.quadTo (center, y, center + radius, y);

    // Horizontal second top.
    path.lineTo (x1 - radius, y);

    // Rounded right corner.
    path.quadTo (x1, y, x1, y + tickHeight);

    painter.setPen (Qt::gray);
    painter.setBrush (Qt::NoBrush);
    painter.drawPath (path);

    // Add dashed lines
    painter.setPen (QPen (Qt::gray, 1, Qt::DashLine));
    painter.drawLine (x0, getY (0), x0, y + radius);
    painter.drawLine (x1, getY (0), x1, y + radius);

    // Repeat count above the bracket.
    painter.drawText (QRectF (x0, y - 20, x1 - x0, 16), Qt::AlignCenter,
                      QString ("x%1").arg (times));
  }

  void drawRepeats (QPainter &painter, const Interval *interval,
                    double parentStart, std::span<double> endPositions,
                    double repeatY) const
  {
    const auto subIntervals = interval->getSubIntervals ();
    const auto repeats = interval->getRepeats ();

    for (auto repeatEnd = endPositions.rbegin ();
         repeatEnd != endPositions.rend (); ++repeatEnd)
      {
        const auto repeatIndex
            = std::distance (repeatEnd, endPositions.rend ()) - 1;

        if (repeatIndex + 1 < repeats.size () && repeats.size () > 0)
          {
            for (std::size_t index = 1;
                 index < repeats.at (repeatIndex + 1).times; ++index)
              {
                const int previousTimes = repeats.at (repeatIndex + 1).times;
                const int previousWidth
                    = (*(repeatEnd - 1) - parentStart) / previousTimes;
                const int width = *repeatEnd - parentStart;
                const int start = parentStart + (index * (previousWidth));
                const int end = start + width;
                drawRepeatBracket (painter, start, end, repeatY,
                                   repeats.at (repeatIndex).times);
              }
          }
        drawRepeatBracket (painter, parentStart, *repeatEnd, repeatY,
                           repeats.at (repeatIndex).times);
        repeatY += 25.0;
      }
  }

private:
  const Workout *m_workout;

  const Interval *m_selected{ nullptr };
  double m_maxPower{ 500.0 };
  double m_powerStep{ 50.0 };
  double m_maxDuration{ 90.0 };
  double m_durationStep{ 10.0 };
  qint16 m_margin{ 50 };
  qint16 m_topAreaHeight{ 100 };
  const QFont m_titleFont{ "Adwaita Sans", 12 };
  const QFont m_standardFont{ "Adwaita Sans", 9 };
};

export class WorkoutViewTests
{
public:
  static std::vector<std::ptrdiff_t>
  testCalculateBlockEnds (const Workouts::Repeats &repeats)
  { return WorkoutView::calculateBlockEnds (repeats); }

  // Observability for the UI test registry: the plot axes only expose the
  // clamped maxima indirectly, so the raw members are read here instead.
  static double maxPowerOf (const WorkoutView &view)
  { return view.m_maxPower; }

  static double powerStepOf (const WorkoutView &view)
  { return view.m_powerStep; }

  static double maxDurationOf (const WorkoutView &view)
  { return view.m_maxDuration; }

  static double durationStepOf (const WorkoutView &view)
  { return view.m_durationStep; }
};
