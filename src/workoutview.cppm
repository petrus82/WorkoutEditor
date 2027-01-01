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

// One power-zone slice of an interval's low-to-high intensity band: the band
// between an interval's low and high target, split at the power-zone
// boundaries it crosses, so every slice renders in its zone's color.
export struct IntensityBandSegment
{
  Workouts::PWZ zone;
  double fromWatts;
  double toWatts;
};

export class WorkoutView : public QWidget
{
  friend class WorkoutViewTests;

public:
  // Defined in the module implementation unit (workoutview.cpp), like every
  // other member function below; this unit keeps declarations and data only.
  explicit WorkoutView (const Workout *workout, const ZoneColors &zoneColors,
                        QWidget *parent);

  void setMaxPower (double watts);

  void setPowerStep (double watts);

  void setMaxDuration (double minutes);

  void setDurationStep (double minutes);

  // The time axis displays minutes or seconds; the caption and the tick
  // labels follow the unit. The model always keeps durations in seconds.
  void setTimeAxisInMinutes (bool inMinutes);

  // --- Axis range ---
  // Adjusting the axis range changes the visible range of one axis in fixed
  // steps (50 W on the power axis, 10 min on the time axis), clamped to the
  // range limits. Growing the range widens it, shrinking narrows it. A range
  // a setter placed outside the limits is never moved further out of them:
  // shrinking never widens a range at or below the floor, growing never
  // narrows a range at or above the ceiling.
  void increasePowerAxisRange ();

  void decreasePowerAxisRange ();

  void increaseTimeAxisRange ();

  void decreaseTimeAxisRange ();

  // Restores the default visible ranges of both axes.
  void resetAxisRanges ();

  QRectF plotArea () const;

  // Rects of the axis captions drawn in paintEvent. The range buttons anchor
  // to them, so tests observe their placement through them.
  QRectF powerAxisCaptionRect () const;

  QRectF timeAxisCaptionRect () const;

  // Width of the time button row the time caption anchors to.
  int timeAxisButtonRowWidth () const;

  QString timeAxisCaption () const;

  QString timeAxisTickLabel (double minutes) const;

  double getX (double minutes) const;

  double getY (double watts) const;

  void reload (const Workout *workout);

  void clearSelection ();

  // Emitted when the plot is clicked: the interval under the cursor, or
  // nullptr when the click misses. Consumers (the main window) connect to
  // this signal.
  Signal<const Interval *> &intervalSelected ();

protected:
  void paintEvent (QPaintEvent *event) override;

  void mousePressEvent (QMouseEvent *event) override;

  void wheelEvent (QWheelEvent *event) override;

  void resizeEvent (QResizeEvent *event) override;

private:
  void paintIntervals (QPainter &painter);

  static std::vector<std::ptrdiff_t>
  calculateBlockEnds (const Repeats &repeats);

  static bool isEndOfBlock (std::span<std::ptrdiff_t> blocks,
                            std::ptrdiff_t currentBlock);

  const Interval *intervalAt (const QPointF &pos) const;

  const Interval *selectedInterval () const;

  void revalidateSelection ();

  std::vector<std::size_t> pathOfInterval (const Interval *target) const;

  bool findIntervalPath (const Interval &interval, const Interval *target,
                         std::vector<std::size_t> &path) const;

  static double intervalDuration (const Interval &interval);

  // The interval's watt intensity at the given target level; zero when the
  // conversion is unavailable.
  static double intervalIntensity (const Interval &interval,
                                   Workouts::Level level
                                   = Workouts::Level::Low);

  // --- Low/high intensity band ---

  // Splits the band between two watt bounds into the power-zone slices it
  // crosses at the given FTP. Zone 7 (> 150 %FTP) has no upper bound, so its
  // slice reaches the band's upper bound.
  // @return The slices from the band's lower to its upper bound, in zone
  //         order; empty without an FTP or an empty band. Bounds are ordered
  //         internally, so swapped inputs yield the same slices.
  static std::vector<IntensityBandSegment>
  calculateIntensityBandSegments (double lowWatts, double highWatts,
                                  double ftp);

  // Draws the band between an interval's differing low and high targets:
  // each crossed zone as a translucent slice of its zone color, the whole
  // band outlined with the interval's selection pen.
  // @param painter The painter to draw with.
  // @param subInterval The interval whose band is drawn.
  // @param selected Whether the interval is selected.
  // @param xLeft Left edge of the interval's column in widget coordinates.
  // @param xRight Right edge of the interval's column in widget coordinates.
  // @post Nothing is drawn for heart-rate intensities, equal targets, a
  //       missing watt conversion, a missing FTP, or an empty band.
  void paintIntensityBand (QPainter &painter, const Interval &subInterval,
                           bool selected, double xLeft, double xRight);

  // Sets an interval rectangle's pen: a thick white pen when selected, the
  // light-gray default otherwise.
  static void setIntervalPen (QPainter &painter, bool selected);

  void drawRepeatBracket (QPainter &painter, double start, double end,
                          double bracketY, unsigned int times) const;

  void drawRepeats (QPainter &painter, const Interval *interval,
                    double parentStart, std::span<double> endPositions,
                    double repeatY) const;

  // --- Axis range controls ---

  // Builds the explicit range controls beside their axis captions: the
  // power buttons above the power caption, the time buttons right of the
  // time caption inside the bottom edge band, and a reset button restoring
  // the default ranges at the bottom-left corner.
  void createAxisRangeButtons ();

  // Styles a range button to blend into the plot: the view's background
  // colour with black text instead of the theme's chrome colours.
  static void styleAxisRangeButton (QToolButton &button);

  // Deterministic width of a sign range button (+/-) from its font metrics:
  // the label advance plus twice the shared padding, capped so a two-button
  // row fits the power caption's centring span whatever the platform's font
  // metrics are. The row layout and the buttons' fixed size share it, so
  // sizeHint() (which ignores the fixed size) never disagrees with the
  // placed geometry.
  static int signAxisRangeButtonWidth (const QToolButton &button);

  // Sizes a sign range button (+/-) deterministically from its font metrics,
  // capped so the two-button row stays inside the power caption's centring
  // span whatever the platform's font metrics are.
  static void sizeSignAxisRangeButton (QToolButton &button);

  // Places the range controls beside their axis captions: the power buttons
  // centred above the power caption, the time buttons right of the time
  // caption flush with the plot's right edge inside the bottom edge band,
  // and the reset button inset in the bottom-left corner. All gaps share
  // one spacing. Runs on construction and on every resize because the
  // placements anchor to the plot geometry.
  void layoutAxisRangeButtons ();

  // Lays a row of sign range buttons out horizontally from (startX, startY),
  // spacing them by the shared axis-range spacing and sizing each button at
  // its deterministic width.
  static void layoutButtonRow (std::span<QToolButton *const> buttons,
                               int startX, int startY);

  // Total width of a horizontal sign-button row including the inter-button
  // spacing, using the buttons' deterministic widths.
  static int buttonRowWidth (std::span<QToolButton *const> buttons);

  // Range buttons disable at the limits: growing cannot widen the range at
  // the ceiling, shrinking cannot narrow it at the floor any further.
  void updateAxisRangeButtonStates ();

  // Shared follow-up for every axis-range change: refreshes the button
  // states and schedules a repaint.
  void refreshAxisRanges ();

  // The edge bands are the margins between the plot frame's outermost lines
  // and the widget edges: the left band holds the watt labels, the bottom
  // band the minute labels. Wheel scrolling only adjusts the axis range
  // inside these bands.
  bool isLeftEdgeBand (const QPointF &position) const;

  bool isBottomEdgeBand (const QPointF &position) const;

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
  // The low/high band: the translucent alpha of a zone slice and the width of
  // the selected interval's pen.
  static constexpr int bandFillAlpha{ 128 };
  static constexpr int selectedPenWidth{ 3 };

  // Point sizes of the title and standard fonts.
  static constexpr int titleFontSize{ 12 };
  static constexpr int standardFontSize{ 9 };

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
  // Padding added around a sign button's label when sizing it
  // deterministically from its font metrics.
  static constexpr int axisButtonPadding{ 8 };
  // The power caption's centre offset from the widget edge, as
  // powerAxisCaptionRect computes it (m_margin stays plotMargin).
  static constexpr int powerCaptionCenterX{
    wattsLabelLeft + ((plotMargin - labelMarginGap) / 2),
  };
  // Widest a sign range button may grow: two sign buttons plus one spacing
  // must fit twice the caption centre's offset - the centred row's span - so
  // the row stays inside the widget whatever the platform's font metrics are.
  static constexpr int maxSignButtonWidth{
    ((2 * powerCaptionCenterX) - axisRangeSpacing) / 2,
  };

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
  const QFont m_titleFont{ "Adwaita Sans", titleFontSize };
  const QFont m_standardFont{ "Adwaita Sans", standardFontSize };
};

export class WorkoutViewTests
{
public:
  // Defined in the module implementation unit (workoutview.cpp). These
  // statics reach into WorkoutView's privates via its friend declaration.

  static std::vector<std::ptrdiff_t>
  testCalculateBlockEnds (const Workouts::Repeats &repeats);

  // The power-zone slices of a low-to-high band at the given FTP; the test
  // seam for the view's band calculation.
  static std::vector<IntensityBandSegment>
  testIntensityBandSegments (double lowWatts, double highWatts, double ftp);

  // Observability for the UI test registry: selection and plot axes are not
  // part of the public widget interface.
  static const Workouts::Interval *selectedInterval (const WorkoutView &view);

  static std::vector<std::size_t> selectedPath (const WorkoutView &view);

  static double maxPowerOf (const WorkoutView &view);

  static QRectF powerAxisCaptionRect (const WorkoutView &view);

  static QRectF timeAxisCaptionRect (const WorkoutView &view);

  static QString timeAxisCaptionOf (const WorkoutView &view);

  static QString timeAxisTickLabelOf (const WorkoutView &view, double minutes);

  static double powerStepOf (const WorkoutView &view);

  static double maxDurationOf (const WorkoutView &view);

  static double durationStepOf (const WorkoutView &view);
};
