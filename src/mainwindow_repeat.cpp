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
 * @brief Rebuilds the repeat panels from an interval's repeats.
 *
 * @param interval The interval whose repeats become panels; nullptr clears the
 *        panels.
 * @param highlightRepeatIndex The repeat whose frame carries the selected
 *        highlight; nullopt highlights none.
 * @post Every existing panel is removed and one panel is created per repeat,
 *       in the workout's repeat order. Each panel is a QFrame whose begin and
 *       end boundary combos offer the parent interval (always a valid anchor,
 *       index -1) followed by one entry per sub-interval — the item data
 *       carries the anchor index that Repeat::begin/end expect — plus a times
 *       spinbox showing the repeat count and a remove button. The frame named
 *       by @p highlightRepeatIndex carries the "selected" dynamic property,
 *       which the frame stylesheet turns into the highlight. The panels are
 *       stacked in the container above the group's Add button. Population runs
 *       under m_populatingFields, so the control handlers do not write the
 *       populated values back.
 */
void MainWindowUI::populateRepeatPanels (
    const Workouts::Interval *interval,
    std::optional<std::size_t> highlightRepeatIndex)
{
  // Remove and destroy every existing panel; the container's own layout stays.
  // takeAt transfers ownership of the layout item to the caller: the panel
  // widget is destroyed explicitly so the rebuild leaves no stale children,
  // and the item itself is owned by the caller. Neither QWidget nor
  // QLayoutItem carries the gsl::owner annotation, hence the justified
  // suppressions below (widget() is null for non-widget items, and deleting
  // a null pointer is a no-op).
  for (QLayoutItem *item{ m_repeatPanelLayout->takeAt (0) }; item != nullptr;
       item = m_repeatPanelLayout->takeAt (0))
    {
      // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
      delete item->widget ();
      // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
      delete item;
    }
  m_repeatPanels.clear ();
  if (interval == nullptr)
    {
      return;
    }
  const auto &repeats{ interval->getRepeats () };
  const auto &subIntervals{ interval->getSubIntervals () };
  const auto parentText{ tr ("Parent interval") };
  for (std::size_t index{ 0 }; index < repeats.size (); ++index)
    {
      auto *panel = getQtObjectPtr<QFrame> (m_repeatPanelContainer);
      panel->setObjectName ("repeatPanelFrame");
      panel->setFrameShape (QFrame::NoFrame);
      // The selected repeat's frame carries the dynamic property the
      // stylesheet turns into the highlight (see frameStyleSheet).
      if (highlightRepeatIndex && *highlightRepeatIndex == index)
        {
          panel->setProperty ("selected", true);
        }
      auto *panelLayout = getQtObjectPtr<QGridLayout> (panel);
      panelLayout->setContentsMargins (groupBoxMargins);
      panelLayout->setVerticalSpacing (fieldSpacing);
      // Join the container's stack: the layout sizes the frame to its
      // controls and stretches it to the group's full width.
      m_repeatPanelLayout->addWidget (panel);

      auto *titleLabel
          = getQtObjectPtr<QLabel> (tr ("Repeat %1").arg (index + 1), panel);
      panelLayout->addWidget (titleLabel, 0, 0, 1, 2);

      // The boundary combos: the parent interval is always offered first,
      // followed by one entry per sub-interval; the item data carries the
      // anchor index that Repeat::begin/end expect.
      auto *beginBox = getQtObjectPtr<QComboBox> (panel);
      auto *endBox = getQtObjectPtr<QComboBox> (panel);
      beginBox->addItem (parentText, parentRepeatIndex);
      endBox->addItem (parentText, parentRepeatIndex);
      for (std::size_t sub{ 0 }; sub < subIntervals.size (); ++sub)
        {
          const auto text{ tr ("Sub-interval %1").arg (sub + 1) };
          beginBox->addItem (text, static_cast<int> (sub));
          endBox->addItem (text, static_cast<int> (sub));
        }
      auto *timesSpin = getQtObjectPtr<QSpinBox> (panel);
      timesSpin->setRange (1, maxRepeatCount);

      // Populate from the repeat's data. An anchor missing from the combos (a
      // sub-interval removed after the repeat was stored) falls back to the
      // parent, which is always offered first.
      const auto &repeat{ repeats.at (index) };
      selectRepeatAnchor (*beginBox, repeat.begin);
      selectRepeatAnchor (*endBox, repeat.end);
      timesSpin->setValue (static_cast<int> (repeat.times));

      panelLayout->addWidget (getQtObjectPtr<QLabel> (tr ("Begin")), 1, 0);
      panelLayout->addWidget (beginBox, 1, 1);
      panelLayout->addWidget (getQtObjectPtr<QLabel> (tr ("End")), 2, 0);
      panelLayout->addWidget (endBox, 2, 1);
      panelLayout->addWidget (getQtObjectPtr<QLabel> (tr ("Times")), 3, 0);
      panelLayout->addWidget (timesSpin, 3, 1);

      // Glyph-only button: a plain minus character stands in for a word
      // label. It spans the panel grid's full width.
      auto *removeButton
          = getQtObjectPtr<QPushButton> (QStringLiteral ("-"), panel);
      panelLayout->addWidget (removeButton, 4, 0, 1, 2);

      // Wire the handlers; the captured index ties each panel to its own
      // repeat. The combo handlers read the anchor from the changed row's
      // item data.
      QObject::connect (beginBox, &QComboBox::currentIndexChanged, this,
                        [this, index] (int row)
                          { onRepeatPanelBeginChanged (index, row); });
      QObject::connect (endBox, &QComboBox::currentIndexChanged, this,
                        [this, index] (int row)
                          { onRepeatPanelEndChanged (index, row); });
      QObject::connect (timesSpin, &QSpinBox::valueChanged, this,
                        [this, index] (int value)
                          { onRepeatPanelTimesChanged (index, value); });
      QObject::connect (removeButton, &QPushButton::clicked, this,
                        [this, index] { removeRepeatPanelAction (index); });

      m_repeatPanels.push_back (RepeatPanel{
          .frame = panel,
          .begin = beginBox,
          .end = endBox,
          .times = timesSpin,
          .remove = removeButton,
      });
    }
}

/**
 * @brief Writes a repeat panel's begin boundary to that repeat.
 *
 * @param index The repeat's index within the panel interval's repeats.
 * @param row The begin combo's changed row; its item data carries the anchor
 *        (-1 is the parent interval, 0.. are sub-interval indices).
 * @post Runs only for user edits on a resolvable repeat (population is
 *       guarded). A begin above the repeat's end would make the sequence
 *       invalid, so such an edit is ignored; otherwise the begin is written to
 *       the repeat in place, the dirty state is marked, and the model and view
 *       are refreshed while the selection is preserved so the panel being
 *       edited is not rebuilt.
 */
void MainWindowUI::onRepeatPanelBeginChanged (std::size_t index, int row)
{
  if (m_populatingFields || index >= m_repeatPanels.size ())
    {
      return;
    }
  const auto anchor{
    m_repeatPanels.at (index).begin->itemData (row).toInt (),
  };
  const auto selected{ selectedPanelInterval () };
  if (!selected)
    {
      return;
    }
  auto *interval{ *selected };
  if (index >= interval->getRepeats ().size ())
    {
      return;
    }
  auto &repeat{ interval->getRepeatAt (index) };
  // A begin above end would make the library throw; ignore such an edit
  // instead. The combos only offer anchors within the interval's
  // sub-interval range, so no further validation is needed.
  if (anchor > repeat.end)
    {
      return;
    }
  repeat.begin = anchor;
  markDirty ();
  refreshModelAndViewPreservingSelection ();
}

/**
 * @brief Writes a repeat panel's end boundary to that repeat.
 *
 * @param index The repeat's index within the panel interval's repeats.
 * @param row The end combo's changed row; its item data carries the anchor
 *        (-1 is the parent interval, 0.. are sub-interval indices).
 * @post Runs only for user edits on a resolvable repeat (population is
 *       guarded). An end below the repeat's begin would make the sequence
 *       invalid, so such an edit is ignored; otherwise the end is written to
 *       the repeat in place, the dirty state is marked, and the model and view
 *       are refreshed while the selection is preserved so the panel being
 *       edited is not rebuilt.
 */
void MainWindowUI::onRepeatPanelEndChanged (std::size_t index, int row)
{
  if (m_populatingFields || index >= m_repeatPanels.size ())
    {
      return;
    }
  const auto anchor{
    m_repeatPanels.at (index).end->itemData (row).toInt (),
  };
  const auto selected{ selectedPanelInterval () };
  if (!selected)
    {
      return;
    }
  auto *interval{ *selected };
  if (index >= interval->getRepeats ().size ())
    {
      return;
    }
  auto &repeat{ interval->getRepeatAt (index) };
  // An end below begin would make the library throw; ignore such an edit
  // instead. The combos only offer anchors within the interval's
  // sub-interval range, so no further validation is needed.
  if (anchor < repeat.begin)
    {
      return;
    }
  repeat.end = anchor;
  markDirty ();
  refreshModelAndViewPreservingSelection ();
}

/**
 * @brief Writes a repeat panel's times to that repeat.
 *
 * @param index The repeat's index within the panel interval's repeats.
 * @param value The new repeat count; the spinbox range keeps it positive.
 * @post Runs only for user edits on a resolvable repeat (population is
 *       guarded). The count is written to the repeat in place, the dirty state
 *       is marked, and the model and view are refreshed while the selection is
 *       preserved — the tree row's label follows the new count on the reload.
 */
void MainWindowUI::onRepeatPanelTimesChanged (std::size_t index, int value)
{
  if (m_populatingFields || value <= 0 || index >= m_repeatPanels.size ())
    {
      return;
    }
  const auto selected{ selectedPanelInterval () };
  if (!selected)
    {
      return;
    }
  auto *interval{ *selected };
  if (index >= interval->getRepeats ().size ())
    {
      return;
    }
  interval->getRepeatAt (index).times = static_cast<unsigned int> (value);
  markDirty ();
  refreshModelAndViewPreservingSelection ();
}

/**
 * @brief Selects the combo item carrying a repeat boundary anchor.
 *
 * @param box The boundary combo to update.
 * @param anchor The anchor index stored in the repeat's boundary.
 * @post The combo selects the item carrying @p anchor; an anchor missing
 *       from the combos (a sub-interval removed after the repeat was
 *       stored) falls back to the parent, which is always offered first.
 */
void MainWindowUI::selectRepeatAnchor (QComboBox &box, std::ptrdiff_t anchor)
{
  const int row{ box.findData (static_cast<int> (anchor)) };
  box.setCurrentIndex (row >= 0 ? row : firstBoundaryComboRow);
}

/**
 * @brief Appends the default repeat to the panel's interval.
 *
 * @post Without a resolvable panel interval nothing happens. The new repeat
 *       spans the parent interval in both boundaries (the always-valid anchor)
 *       at the default times; its editable panel then lets the user adjust the
 *       boundaries and count. Otherwise the dirty state is marked, the model
 *       and view are refreshed, and the previous selection is re-established
 *       so the repeat panels are rebuilt and the new repeat's panel appears.
 */
void MainWindowUI::addRepeatAction ()
{
  const auto selected{ selectedPanelInterval () };
  if (!selected)
    {
      return;
    }
  auto *interval{ *selected };
  const auto previousPath{ m_selectedPath };
  interval->addRepeat (Workouts::Repeat{
      .begin = parentRepeatIndex,
      .end = parentRepeatIndex,
      .times = static_cast<unsigned int> (defaultRepeatTimes),
  });
  markDirty ();
  refreshModelAndView ();
  // Re-establish the selection so the repeat panels are rebuilt and the new
  // repeat's editable panel appears.
  restoreSelectionAfterSubChange (previousPath);
}

/**
 * @brief Removes the repeat at the given index from the panel's interval.
 *
 * @param index The repeat's index within the panel interval's repeats.
 * @post Without a resolvable panel interval or with an out-of-range index
 *       nothing happens. Otherwise the repeat is removed, the dirty state is
 *       marked, the model and view are refreshed, and the previous selection
 * is re-established so the repeat panels are rebuilt without the removed one
 * (falling back to the interval row when the removed repeat's row was the
 * selection).
 */
void MainWindowUI::removeRepeatPanelAction (std::size_t index)
{
  const auto selected{ selectedPanelInterval () };
  if (!selected)
    {
      return;
    }
  auto *interval{ *selected };
  // removeRepeat throws on an invalid index; the bounds check rules that out.
  if (index >= interval->getRepeats ().size ())
    {
      return;
    }
  const auto previousPath{ m_selectedPath };
  interval->removeRepeat (static_cast<std::ptrdiff_t> (index));
  markDirty ();
  refreshModelAndView ();
  // Re-establish the selection so the repeat panels are rebuilt without the
  // removed one.
  restoreSelectionAfterSubChange (previousPath);
}