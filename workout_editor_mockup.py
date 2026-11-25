#!/usr/bin/env python3
"""Workout Editor — QtWidgets UI mockup for training intervals.

Model
-----
* A workout is an ordered sequence of intervals; FTP is a workout attribute.
* Every interval — top-level or sub-interval — has the same shape:
    duration (s), intensity (W), zone (Z1..Z6),
    an optional repeat node, and sub-intervals (child intervals that form
    the repeated sequence).  A sub-interval is otherwise not different
    from its parent interval, so the structure is recursive:
    interval -> [repeat, sub-interval, ...]  (repeat node comes first).
* The repeated unit of an interval is [the interval, then its
  sub-intervals, each expanded recursively]; its total span is that unit
  times the repeat count.
* Zones are derived from intensity relative to the workout FTP
  (Z1 <55%, Z2 55-75%, Z3 75-85%, Z4 85-100%, Z5 100-110%, Z6 >110% of FTP)
  and can be overridden per interval via the zone buttons above the plot.

Layout
------
* Toolbar:  Open, Save, Add interval, Remove interval,
            Add sub-interval, Remove sub-interval
* Left:     tree view — workout root, then intervals, with the repeat node
           first, followed by sub-intervals
* Middle:   Z1..Z6 zone buttons, spinboxes for max power / max duration,
           timeline (bar width = duration, bar height = intensity)
* Right:    details of the selected node —
            workout:  total duration, NP, intensity factor, TSS, FTP
            interval: duration, intensity, zone, repeat, sub-intervals

TSS: NP = (sum p^4*dt / T)^(1/4);  IF = NP / FTP;  TSS = min * IF^2 * 60/105

Run normally:      python3 workout_editor_mockup.py
Screenshot mode:   QT_QPA_PLATFORM=offscreen python3 workout_editor_mockup.py --screenshot out.png
"""

import json
import sys
from dataclasses import dataclass, field

from PyQt6 import QtWidgets, QtGui, QtCore
from PyQt6.QtCore import Qt, QSize

APP_NAME = "Workout Editor"
DEFAULT_DURATION_MIN = 60   # minutes -> default display window
DEFAULT_MAX_POWER = 500     # watts -> default max displayed power
DEFAULT_FTP = 300           # watts -> default FTP

ZONE_NAMES = ("Z1", "Z2", "Z3", "Z4", "Z5", "Z6")
ZONE_COLORS = (
    (144, 238, 144),
    (76, 175, 80),
    (255, 202, 40),
    (255, 152, 0),
    (239, 108, 0),
    (229, 57, 53),
)
# (low, high) fraction of FTP for each zone
ZONE_LIMITS = ((0.0, 0.55), (0.55, 0.75), (0.75, 0.85),
               (0.85, 1.00), (1.00, 1.10), (1.10, float("inf")))
KIND_ROLE = 0x0101  # custom item role: "workout" | "interval" | "repeat" | "sub-interval"
INTERVAL_KINDS = ("interval", "repeat", "sub-interval")


def derive_zone(watts: int, ftp: int) -> int:
    r = watts / ftp if ftp > 0 else 0.0
    for i, (lo, hi) in enumerate(ZONE_LIMITS):
        if lo <= r < hi:
            return i + 1
    return 6


def zone_color(z: int):
    return ZONE_COLORS[z - 1]


def zone_text_color(z: int):
    return (34, 34, 34) if z <= 3 else (255, 255, 255)


def fmt_mmss(s: int) -> str:
    return f"{s // 60}:{s % 60:02d}"


def fmt_hms(s: int) -> str:
    return f"{s // 3600}:{(s % 3600) // 60:02d}:{s % 60:02d}"


# ---------------------------------------------------------------------- model


@dataclass
class Repeat:
    count: int = 1


@dataclass
class Interval:
    duration: int = 300        # seconds
    intensity: int = 200       # watts
    zone: int = 1              # 1..6
    repeat: "Repeat | None" = None
    subs: list = field(default_factory=list)

    @property
    def has_subs(self) -> bool:
        return bool(self.subs)

    def unit(self) -> list:
        """[this interval] + each sub-interval expanded recursively."""
        segs = [self]
        for s in self.subs:
            segs.extend(s.unit())
        return segs

    def count(self) -> int:
        return self.repeat.count if self.repeat is not None else 1

    def span(self) -> int:
        """Total seconds on the timeline, repeats included."""
        return sum(s.duration for s in self.unit()) * self.count()

    @property
    def label(self) -> str:
        return f"{fmt_mmss(self.duration)} @ {self.intensity} W"

    def to_dict(self) -> dict:
        return {
            "duration": self.duration,
            "intensity": self.intensity,
            "zone": self.zone,
            "repeat": None if self.repeat is None else {"count": self.repeat.count},
            "subs": [s.to_dict() for s in self.subs],
        }

    @classmethod
    def from_dict(cls, d: dict) -> "Interval":
        r = d.get("repeat")
        return cls(
            duration=int(d.get("duration", 300)),
            intensity=int(d.get("intensity", 200)),
            zone=int(d.get("zone", 1)),
            subs=[cls.from_dict(s) for s in d.get("subs", [])],
            repeat=Repeat(int(r["count"])) if r else None,
        )


@dataclass
class Workout:
    name: str = "Workout"
    ftp: int = DEFAULT_FTP
    intervals: list = field(default_factory=list)

    def segments(self) -> list:
        """Fully expanded bar sequence of the whole workout."""
        segs = []
        for iv in self.intervals:
            segs.extend(iv.unit() * iv.count())
        return segs

    def total_seconds(self) -> int:
        return sum(s.duration for s in self.segments())

    def np(self) -> float:
        """Normalized power: (sum p^4 * dt / T)^(1/4)."""
        segs = self.segments()
        t = sum(s.duration for s in segs)
        if t == 0:
            return 0.0
        return (sum(s.intensity ** 4 * s.duration for s in segs) / t) ** 0.25

    def ifactor(self) -> float:
        return self.np() / self.ftp if self.ftp > 0 else 0.0

    def tss(self) -> float:
        return (self.total_seconds() / 60) * self.ifactor() ** 2 * 60 / 105

    def to_dict(self) -> dict:
        return {"name": self.name, "ftp": self.ftp,
                "intervals": [iv.to_dict() for iv in self.intervals]}

    @classmethod
    def from_dict(cls, d: dict) -> "Workout":
        return cls(name=d.get("name", "Workout"), ftp=int(d.get("ftp", DEFAULT_FTP)),
                   intervals=[Interval.from_dict(x) for x in d.get("intervals", [])])


def sample_workout() -> Workout:
    """FTP 300 W:
       8:00 @ 150 W (Z1) · (2:00 @ 450 W + 3:00 @ 200 W) ×4 ·
       (2:00 @ 225 W + 2:00 @ 300 W) ×2 · 4:00 @ 120 W (Z1)  => 40 min."""
    w = Workout(ftp=DEFAULT_FTP)
    w.intervals.append(Interval(480, 150, derive_zone(150, DEFAULT_FTP)))
    hard = Interval(120, 450, derive_zone(450, DEFAULT_FTP))
    hard.subs.append(Interval(180, 200, derive_zone(200, DEFAULT_FTP)))
    hard.repeat = Repeat(4)
    w.intervals.append(hard)
    mid = Interval(120, 225, derive_zone(225, DEFAULT_FTP))
    mid.subs.append(Interval(120, 300, derive_zone(300, DEFAULT_FTP)))
    mid.repeat = Repeat(2)
    w.intervals.append(mid)
    w.intervals.append(Interval(240, 120, derive_zone(120, DEFAULT_FTP)))
    return w


# ---------------------------------------------------------------------- timeline


class TimelineWidget(QtWidgets.QWidget):
    """Draws the intervals as bars: width = duration, height = intensity,
    colored by zone.  No labels below the baseline."""

    def __init__(self, parent=None):
        super().__init__(parent)
        self.workout: list = []
        self.display_duration = DEFAULT_DURATION_MIN * 60
        self.max_power = DEFAULT_MAX_POWER
        self.setMinimumSize(700, 300)

    def paintEvent(self, ev):
        p = QtGui.QPainter(self)
        p.setRenderHint(QtGui.QPainter.RenderHint.Antialiasing)
        w, h = self.width(), self.height()

        def font_at(size, bold=False):
            f = QtGui.QFont(self.font())
            f.setPointSize(size)
            if bold:
                f.setWeight(QtGui.QFont.Weight.Bold)
            p.setFont(f)

        mL, mR, mT, mB = 64, 14, 10, 34
        plot = QtCore.QRectF(mL, mT, w - mL - mR, h - mT - mB)
        base_y = plot.bottom()

        p.fillRect(self.rect(), self.palette().color(QtGui.QPalette.ColorRole.Window))

        # ---- grid: vertical (time) + horizontal (power)
        p.setPen(QtGui.QPen(QtGui.QColor(205, 210, 220), 1))
        tstep = max(60, self.display_duration // 12)
        t = 0
        while t <= self.display_duration:
            x = plot.x() + plot.width() * t / self.display_duration
            p.drawLine(int(x), int(plot.top()), int(x), int(base_y))
            t += tstep
        pstep = max(50, int(self.max_power / 5))
        pw = 0
        while pw <= self.max_power:
            y = base_y - plot.height() * pw / self.max_power
            p.drawLine(int(plot.left()), int(y), int(plot.right()), int(y))
            pw += pstep

        # ---- axes
        p.setPen(QtGui.QPen(QtGui.QColor(110, 116, 128), 1))
        p.drawRect(plot)
        font_at(8)
        t = 0
        while t <= self.display_duration:
            x = plot.x() + plot.width() * t / self.display_duration
            p.drawText(QtCore.QRectF(x - 24, base_y + 18, 48, 14),
                       Qt.AlignmentFlag.AlignHCenter, fmt_mmss(t))
            t += tstep
        pw = 0
        while pw <= self.max_power:
            y = base_y - plot.height() * pw / self.max_power
            p.drawText(QtCore.QRectF(mL - 44, y - 6, 38, 12),
                       Qt.AlignmentFlag.AlignRight | Qt.AlignmentFlag.AlignVCenter, str(pw))
            pw += pstep
        p.drawText(QtCore.QRectF(plot.center().x() - 24, h - 14, 48, 12),
                   Qt.AlignmentFlag.AlignHCenter, "time")
        p.save()
        p.translate(18, plot.center().y())
        p.rotate(90)
        p.drawText(QtCore.QRectF(-40, -6, 80, 12), Qt.AlignmentFlag.AlignHCenter, "power (W)")
        p.restore()

        if not self.workout:
            font_at(10)
            p.drawText(plot.toRect(), Qt.AlignmentFlag.AlignCenter,
                       "No intervals — use “Add interval”.")
            return

        offset = 0
        scale_x = plot.width() / self.display_duration
        scale_y = plot.height() / self.max_power

        for idx, iv in enumerate(self.workout):
            x0 = plot.x() + offset * scale_x
            x1 = plot.x() + (offset + iv.span()) * scale_x

            # faint separator at the start of each top-level interval
            if idx > 0:
                p.setPen(QtGui.QPen(QtGui.QColor(180, 186, 196), 1))
                p.drawLine(int(x0), int(plot.top()), int(x0), int(base_y))

            # unit = [interval, sub-intervals...] drawn repeat.count times
            cum = 0
            for _rep in range(iv.count()):
                for seg in iv.unit():
                    bx = plot.x() + (offset + cum) * scale_x
                    bw = seg.duration * scale_x
                    bh = max(2.0, seg.intensity * scale_y)
                    c = zone_color(seg.zone)
                    p.setPen(QtGui.QPen(QtGui.QColor(int(c[0] * 0.55), int(c[1] * 0.55),
                                                  int(c[2] * 0.55)), 1))
                    p.setBrush(QtGui.QBrush(QtGui.QColor(*c)))
                    p.drawRect(QtCore.QRectF(bx, base_y - bh, max(1.5, bw), bh))
                    tc = zone_text_color(seg.zone)
                    if bw >= 30:
                        font_at(7)
                        p.setPen(QtGui.QColor(*tc))
                        p.drawText(QtCore.QRectF(bx + 3, base_y - bh + 2, bw - 6, bh - 4),
                                 Qt.AlignmentFlag.AlignLeft | Qt.AlignmentFlag.AlignVCenter,
                                 f"{seg.intensity} W")
                    if bw >= 30 and bh >= 24:
                        font_at(7)
                        p.setPen(QtGui.QColor(*tc))
                        p.drawText(QtCore.QRectF(bx + 3, base_y - 14, bw - 6, 12),
                                 Qt.AlignmentFlag.AlignLeft | Qt.AlignmentFlag.AlignBottom,
                                 fmt_mmss(seg.duration))
                    cum += seg.duration
            offset += iv.span()

        # ---- overflow marker when the workout exceeds the display window
        if offset > self.display_duration:
            p.setPen(QtGui.QPen(QtGui.QColor(200, 60, 60), 1, Qt.PenStyle.DashLine))
            p.drawLine(int(plot.right()), int(plot.top()), int(plot.right()), int(base_y))
            font_at(8)
            p.setPen(QtGui.QColor(200, 60, 60))
            p.drawText(QtCore.QRectF(plot.right() - 120, plot.top() + 2, 118, 14),
                       Qt.AlignmentFlag.AlignRight | Qt.AlignmentFlag.AlignTop,
                       "overflows window")

        p.end()


# ---------------------------------------------------------------------- editor


class WorkoutEditor(QtWidgets.QMainWindow):
    def __init__(self):
        super().__init__()
        self.setWindowTitle(APP_NAME)
        self.resize(1280, 720)
        self.workout = sample_workout()
        self._build_ui()
        self._rebuild_tree()
        self._refresh_all()

    # ------------------------------------------------------- UI layout

    def _build_ui(self):
        # ---- toolbar
        tb = self.addToolBar("Workout")
        tb.setMovable(False)
        tb.setIconSize(QSize(16, 16))
        self.act_open = QtGui.QAction("Open", self)
        self.act_open.triggered.connect(self.open_file)
        self.act_save = QtGui.QAction("Save", self)
        self.act_save.triggered.connect(self.save_file)
        self.act_add = QtGui.QAction("Add interval", self)
        self.act_add.triggered.connect(self.add_interval)
        self.act_remove = QtGui.QAction("Remove interval", self)
        self.act_remove.triggered.connect(self.remove_interval)
        self.act_add_sub = QtGui.QAction("Add sub-interval", self)
        self.act_add_sub.triggered.connect(self.add_sub)
        self.act_remove_sub = QtGui.QAction("Remove sub-interval", self)
        self.act_remove_sub.triggered.connect(self.remove_sub)
        for a in (self.act_open, self.act_save, self.act_add,
                 self.act_remove, self.act_add_sub, self.act_remove_sub):
            tb.addAction(a)

        central = QtWidgets.QWidget(self)
        root = QtWidgets.QHBoxLayout(central)
        root.setContentsMargins(10, 10, 10, 10)
        root.setSpacing(10)

        # ---- left: tree view
        left = QtWidgets.QWidget()
        left.setFixedWidth(400)
        left_lay = QtWidgets.QVBoxLayout(left)
        tree_box = QtWidgets.QGroupBox("Workout tree")
        tree_lay = QtWidgets.QVBoxLayout(tree_box)
        self.tree = QtWidgets.QTreeWidget()
        self.tree.setHeaderLabels(["Name", "Duration", "Intensity", "Zone", "Repeat"])
        self.tree.setColumnWidth(0, 170)
        self.tree.setColumnWidth(1, 70)
        self.tree.setColumnWidth(2, 80)
        self.tree.setColumnWidth(3, 45)
        self.tree.setColumnWidth(4, 55)
        self.tree.setRootIsDecorated(True)
        tree_lay.addWidget(self.tree)
        left_lay.addWidget(tree_box, 1)
        root.addWidget(left, 0)

        # ---- middle: zone buttons, view spinboxes, timeline, status
        middle = QtWidgets.QWidget()
        mid_lay = QtWidgets.QVBoxLayout(middle)
        mid_lay.setSpacing(8)

        zone_row = QtWidgets.QHBoxLayout()
        self.zone_btns = []
        for z in range(1, 7):
            b = QtWidgets.QPushButton(ZONE_NAMES[z - 1])
            b.setFixedHeight(24)
            b.setCursor(Qt.CursorShape.PointingHandCursor)
            b.clicked.connect(lambda _z=z: self._set_zone(_z))
            self.zone_btns.append(b)
            zone_row.addWidget(b)
        zone_row.addStretch(1)
        mid_lay.addLayout(zone_row)

        spin_row = QtWidgets.QHBoxLayout()
        spin_row.addWidget(QtWidgets.QLabel("Max duration:"))
        self.spin_duration = QtWidgets.QSpinBox()
        self.spin_duration.setRange(1, 1440)
        self.spin_duration.setSingleStep(5)
        self.spin_duration.setValue(DEFAULT_DURATION_MIN)
        spin_row.addWidget(self.spin_duration)
        self.lbl_duration = QtWidgets.QLabel(f"{DEFAULT_DURATION_MIN} min")
        spin_row.addWidget(self.lbl_duration)
        spin_row.addSpacing(18)
        spin_row.addWidget(QtWidgets.QLabel("Max power:"))
        self.spin_max = QtWidgets.QSpinBox()
        self.spin_max.setRange(50, 5000)
        self.spin_max.setSingleStep(50)
        self.spin_max.setValue(DEFAULT_MAX_POWER)
        spin_row.addWidget(self.spin_max)
        self.lbl_max = QtWidgets.QLabel(f"{DEFAULT_MAX_POWER} W")
        spin_row.addWidget(self.lbl_max)
        spin_row.addStretch(1)
        mid_lay.addLayout(spin_row)

        tl_box = QtWidgets.QGroupBox("Timeline — width: duration · height: intensity (W)")
        tl_lay = QtWidgets.QVBoxLayout(tl_box)
        self.timeline = TimelineWidget()
        self.timeline.workout = self.workout.intervals
        tl_lay.addWidget(self.timeline)
        mid_lay.addWidget(tl_box, 1)

        self.status = QtWidgets.QLabel()
        mid_lay.addWidget(self.status)
        root.addWidget(middle, 1)

        # ---- right: details of the selected node
        right = QtWidgets.QWidget()
        right.setFixedWidth(330)
        right_lay = QtWidgets.QVBoxLayout(right)
        det_box = QtWidgets.QGroupBox("Details — selected node")
        det_lay = QtWidgets.QVBoxLayout(det_box)
        self.details_stack = QtWidgets.QStackedWidget()

        # page 0: workout details
        w_page = QtWidgets.QWidget()
        w_lay = QtWidgets.QVBoxLayout(w_page)
        w_form = QtWidgets.QFormLayout()
        self.lbl_wname = QtWidgets.QLabel("—")
        w_form.addRow("Workout", self.lbl_wname)
        self.lbl_total = QtWidgets.QLabel("—")
        w_form.addRow("Total duration", self.lbl_total)
        self.lbl_np = QtWidgets.QLabel("—")
        w_form.addRow("NP", self.lbl_np)
        self.lbl_if = QtWidgets.QLabel("—")
        w_form.addRow("Intensity factor", self.lbl_if)
        self.lbl_tss = QtWidgets.QLabel("—")
        w_form.addRow("Training stress", self.lbl_tss)
        self.spin_ftp = QtWidgets.QSpinBox()
        self.spin_ftp.setRange(1, 1000)
        self.spin_ftp.setSingleStep(10)
        self.spin_ftp.setValue(DEFAULT_FTP)
        w_form.addRow("FTP (W)", self.spin_ftp)
        w_lay.addLayout(w_form)
        w_lay.addStretch(1)
        self.details_stack.addWidget(w_page)

        # page 1: interval details
        i_page = QtWidgets.QWidget()
        i_lay = QtWidgets.QVBoxLayout(i_page)
        i_form = QtWidgets.QFormLayout()
        self.lbl_name = QtWidgets.QLabel("—")
        i_form.addRow("Interval", self.lbl_name)
        dur_row = QtWidgets.QHBoxLayout()
        self.spin_dur = QtWidgets.QSpinBox()
        self.spin_dur.setRange(0, 86400)
        self.spin_dur.setSingleStep(30)
        self.lbl_dur = QtWidgets.QLabel("—")
        dur_row.addWidget(self.spin_dur)
        dur_row.addWidget(self.lbl_dur)
        dur_row.addStretch(1)
        i_form.addRow("Duration", dur_row)
        int_row = QtWidgets.QHBoxLayout()
        self.spin_int = QtWidgets.QSpinBox()
        self.spin_int.setRange(0, 5000)
        self.spin_int.setSingleStep(10)
        self.lbl_int = QtWidgets.QLabel("—")
        int_row.addWidget(self.spin_int)
        int_row.addWidget(self.lbl_int)
        int_row.addStretch(1)
        i_form.addRow("Intensity", int_row)
        self.combo_zone = QtWidgets.QComboBox()
        self.combo_zone.addItems(ZONE_NAMES)
        i_form.addRow("Zone", self.combo_zone)
        rep_row = QtWidgets.QHBoxLayout()
        self.spin_count = QtWidgets.QSpinBox()
        self.spin_count.setRange(2, 99)
        self.spin_count.setValue(2)
        self.btn_repeat = QtWidgets.QPushButton("Add repeat")
        rep_row.addWidget(self.spin_count)
        rep_row.addWidget(self.btn_repeat)
        rep_row.addStretch(1)
        i_form.addRow("Repeat", rep_row)
        self.sub_table = QtWidgets.QTableWidget(0, 5)
        self.sub_table.setHorizontalHeaderLabels(
            ["Sub-interval", "Duration", "Intensity", "Zone", "Repeat"])
        self.sub_table.setEditTriggers(QtWidgets.QAbstractItemView.EditTrigger.NoEditTriggers)
        self.sub_table.verticalHeader().hide()
        self.sub_table.setFixedHeight(30)
        i_form.addRow("Sub-intervals", self.sub_table)
        i_lay.addLayout(i_form)
        i_lay.addStretch(1)
        self.details_stack.addWidget(i_page)

        det_lay.addWidget(self.details_stack, 1)
        right_lay.addWidget(det_box, 1)
        root.addWidget(right, 0)

        self.setCentralWidget(central)

        # ---- help menu
        menubar = self.menuBar()
        help_menu = menubar.addMenu("Help")
        help_menu.addAction("About zones", self.about_zones)
        help_menu.addAction("About repeats", self.about_repeats)
        help_menu.addAction("About TSS / NP", self.about_tss)

        # ---- signals
        self.tree.itemSelectionChanged.connect(self._on_select)
        self.spin_ftp.valueChanged.connect(self._commit_ftp)
        self.spin_dur.valueChanged.connect(self._commit_interval)
        self.spin_int.valueChanged.connect(self._commit_interval)
        self.combo_zone.currentIndexChanged.connect(self._commit_zone)
        self.spin_count.valueChanged.connect(self._commit_count)
        self.btn_repeat.clicked.connect(self._toggle_repeat)
        self.spin_duration.valueChanged.connect(self._on_view)
        self.spin_max.valueChanged.connect(self._on_view)

        self._on_view()
        self._on_select()

    # ------------------------------------------------------- tree

    def _add_item(self, parent, iv: Interval, kind: str) -> QtWidgets.QTreeWidgetItem:
        texts = [iv.label, fmt_mmss(iv.duration), f"{iv.intensity} W",
                 ZONE_NAMES[iv.zone - 1],
                 f"×{iv.repeat.count}" if iv.repeat is not None else "—"]
        item = QtWidgets.QTreeWidgetItem(texts)
        item.setData(0, Qt.ItemDataRole.UserRole, iv)
        item.setData(0, KIND_ROLE, kind)
        parent.addChild(item)
        if iv.repeat is not None and iv.repeat.count > 1:
            rep = QtWidgets.QTreeWidgetItem(["Repeat", "—", "—", "—", f"×{iv.repeat.count}"])
            rep.setData(0, Qt.ItemDataRole.UserRole, iv)
            rep.setData(0, KIND_ROLE, "repeat")
            item.addChild(rep)
        for s in iv.subs:
            self._add_item(item, s, "sub-interval")
        return item

    def _find_item(self, iv, kind=None, parent=None):
        parent = parent if parent is not None else self.tree.invisibleRootItem()
        for i in range(parent.childCount()):
            ch = parent.child(i)
            if ch.data(0, Qt.ItemDataRole.UserRole) is iv and \
               (kind is None or ch.data(0, KIND_ROLE) == kind):
                return ch
            found = self._find_item(iv, kind, ch)
            if found is not None:
                return found
        return None

    def _rebuild_tree(self, select=None):
        prev = self._selected_node()
        self.tree.clear()
        root = QtWidgets.QTreeWidgetItem([self.workout.name, "—", "—", "—", "—"])
        root.setData(0, Qt.ItemDataRole.UserRole, self.workout)
        root.setData(0, KIND_ROLE, "workout")
        self.tree.addTopLevelItem(root)
        for iv in self.workout.intervals:
            self._add_item(root, iv, "interval")
        self.tree.expandAll()
        if select is not None:
            target = self._find_item(select)
        else:
            target = self._find_item(prev[1], prev[0]) if prev else None
        self.tree.setCurrentItem(target if target is not None else root)

    def _selected_node(self):
        item = self.tree.currentItem()
        if item is None:
            return None, None
        return item.data(0, KIND_ROLE), item.data(0, Qt.ItemDataRole.UserRole)

    # ------------------------------------------------------- selection & details

    def _on_select(self):
        kind, iv = self._selected_node()
        if iv is not None and kind in INTERVAL_KINDS:
            self.details_stack.setCurrentIndex(1)
            self._populate_interval_page(iv)
        else:
            self.details_stack.setCurrentIndex(0)
            self._populate_workout_page()
        self._refresh_zone_buttons()
        self._update_action_states()

    def _populate_workout_page(self):
        widgets = (self.spin_ftp,)
        for w in widgets:
            w.blockSignals(True)
        self.lbl_wname.setText(self.workout.name)
        self.lbl_total.setText(fmt_hms(self.workout.total_seconds()))
        self.lbl_np.setText(f"{self.workout.np():.0f} W")
        self.lbl_if.setText(f"{self.workout.ifactor():.2f}")
        self.lbl_tss.setText(f"{self.workout.tss():.1f}")
        self.spin_ftp.setValue(self.workout.ftp)
        for w in widgets:
            w.blockSignals(False)

    def _populate_interval_page(self, iv: Interval):
        # Populate with signals blocked so programmatic setValue() can't
        # fire _commit and write a stale value back into the model.
        widgets = (self.spin_dur, self.spin_int, self.combo_zone, self.spin_count)
        for w in widgets:
            w.blockSignals(True)
        self.lbl_name.setText(iv.label)
        self.spin_dur.setValue(iv.duration)
        self.lbl_dur.setText(fmt_mmss(iv.duration))
        self.spin_int.setValue(iv.intensity)
        self.lbl_int.setText(f"{iv.intensity} W")
        self.combo_zone.setCurrentIndex(iv.zone - 1)
        self.spin_count.setValue(iv.repeat.count if iv.repeat is not None else 2)
        self.btn_repeat.setText("Remove repeat" if iv.repeat is not None else "Add repeat")
        for w in widgets:
            w.blockSignals(False)
        self._populate_sub_table(iv)

    def _populate_sub_table(self, iv: Interval):
        self.sub_table.setRowCount(0)
        for s in iv.subs:
            r = self.sub_table.rowCount()
            self.sub_table.insertRow(r)
            self.sub_table.setItem(r, 0, QtWidgets.QTableWidgetItem(s.label))
            self.sub_table.setItem(r, 1, QtWidgets.QTableWidgetItem(fmt_mmss(s.duration)))
            self.sub_table.setItem(r, 2, QtWidgets.QTableWidgetItem(f"{s.intensity} W"))
            self.sub_table.setItem(r, 3, QtWidgets.QTableWidgetItem(ZONE_NAMES[s.zone - 1]))
            self.sub_table.setItem(r, 4,
                                 QtWidgets.QTableWidgetItem(f"×{s.repeat.count}"
                                                          if s.repeat is not None else "—"))
        self.sub_table.setFixedHeight(30 + 24 * self.sub_table.rowCount())

    def _refresh_zone_buttons(self):
        kind, iv = self._selected_node()
        active = iv.zone if iv is not None and kind in INTERVAL_KINDS else None
        for z, b in enumerate(self.zone_btns, start=1):
            b.setEnabled(iv is not None and kind in INTERVAL_KINDS)
            c = zone_color(z)
            tc = zone_text_color(z)
            border = "2px solid #2b2b2b" if active == z else "1px solid #b8b8b8"
            weight = "bold" if active == z else "normal"
            b.setStyleSheet(
                f"QPushButton {{ background-color: rgb({c[0]},{c[1]},{c[2]}); "
                f"color: rgb({tc[0]},{tc[1]},{tc[2]}); border-radius: 3px; "
                f"border: {border}; padding: 2px 7px; font-weight: {weight}; }}")

    def _update_action_states(self):
        kind, iv = self._selected_node()
        self.act_remove.setEnabled(kind in ("interval", "sub-interval"))
        self.act_add_sub.setEnabled(kind in ("interval", "sub-interval"))
        self.act_remove_sub.setEnabled(kind == "sub-interval")

    def _update_status(self):
        total = self.workout.total_seconds()
        window = self.spin_duration.value() * 60
        extra = f"  (overflows by {fmt_mmss(total - window)})" if total > window else ""
        self.status.setText(
            f"Workout total: {fmt_hms(total)}   ·   window: {fmt_hms(window)}   ·   "
            f"max power: {self.spin_max.value()} W{extra}")

    def _on_view(self):
        self.timeline.display_duration = self.spin_duration.value() * 60
        self.timeline.max_power = self.spin_max.value()
        self.lbl_duration.setText(f"{self.spin_duration.value()} min")
        self.lbl_max.setText(f"{self.spin_max.value()} W")
        self.timeline.update()
        self._update_status()

    # ------------------------------------------------------- editing

    def _refresh_all(self, select=None):
        self._rebuild_tree(select)
        self.timeline.workout = self.workout.intervals
        self.timeline.update()
        self._on_select()
        self._update_status()

    def _commit_interval(self):
        kind, iv = self._selected_node()
        if iv is None or kind not in INTERVAL_KINDS:
            return
        iv.duration = self.spin_dur.value()
        iv.intensity = self.spin_int.value()
        iv.zone = derive_zone(iv.intensity, self.workout.ftp)
        if iv.repeat is not None:
            iv.repeat.count = self.spin_count.value()
        self._refresh_all()

    def _commit_count(self):
        kind, iv = self._selected_node()
        if iv is None or kind not in INTERVAL_KINDS or iv.repeat is None:
            return
        iv.repeat.count = self.spin_count.value()
        self._refresh_all()

    def _commit_zone(self):
        kind, iv = self._selected_node()
        if iv is None or kind not in INTERVAL_KINDS:
            return
        iv.zone = self.combo_zone.currentIndex() + 1
        self._refresh_all()

    def _toggle_repeat(self):
        kind, iv = self._selected_node()
        if iv is None or kind not in INTERVAL_KINDS:
            return
        if iv.repeat is None:
            iv.repeat = Repeat(max(2, self.spin_count.value()))
        else:
            iv.repeat = None
        self._refresh_all()

    def _commit_ftp(self):
        self.workout.ftp = self.spin_ftp.value()

        def walk(node: Interval):
            node.zone = derive_zone(node.intensity, self.workout.ftp)
            for s in node.subs:
                walk(s)

        for iv in self.workout.intervals:
            walk(iv)
        self._refresh_all()

    def _set_zone(self, z: int):
        kind, iv = self._selected_node()
        if iv is None or kind not in INTERVAL_KINDS:
            return
        iv.zone = z
        self._refresh_all()

    # ------------------------------------------------------- actions

    def add_interval(self):
        iv = Interval(300, 200, derive_zone(200, self.workout.ftp))
        self.workout.intervals.append(iv)
        self._refresh_all(select=iv)

    def remove_interval(self):
        kind, iv = self._selected_node()
        if kind not in ("interval", "sub-interval"):
            return
        if iv in self.workout.intervals:
            self.workout.intervals.remove(iv)
        else:
            parent = self._find_parent(iv)
            if parent is not None:
                parent.subs.remove(iv)
        self._refresh_all()

    def add_sub(self):
        kind, iv = self._selected_node()
        if kind not in ("interval", "sub-interval"):
            return
        sub = Interval(120, 300, derive_zone(300, self.workout.ftp))
        iv.subs.append(sub)
        self._refresh_all(select=sub)

    def remove_sub(self):
        kind, iv = self._selected_node()
        if kind != "sub-interval":
            return
        parent = self._find_parent(iv)
        if parent is not None:
            parent.subs.remove(iv)
        self._refresh_all()

    def _find_parent(self, iv: Interval):
        for top in self.workout.intervals:
            def walk(node):
                for s in node.subs:
                    if s is iv:
                        return node
                    f = walk(s)
                    if f is not None:
                        return f
                return None
            f = walk(top)
            if f is not None:
                return f
        return None

    # ------------------------------------------------------- file io

    def save_file(self):
        path = QtWidgets.QFileDialog.getSaveFileName(self, "Save workout", "workout.json",
                                                     "JSON files (*.json)")
        if path:
            with open(path, "w") as f:
                json.dump(self.workout.to_dict(), f, indent=2)

    def open_file(self):
        path = QtWidgets.QFileDialog.getOpenFileName(self, "Open workout", "workout.json",
                                                     "JSON files (*.json)")
        if path:
            with open(path) as f:
                self.workout = Workout.from_dict(json.load(f))
            self._rebuild_tree()
            self._refresh_all()

    # ------------------------------------------------------- help

    def about_zones(self):
        QtWidgets.QMessageBox.information(
            self, "About zones",
            "The six training zones are defined relative to the workout FTP:\n"
            "Z1 < 55% FTP · Z2 55–75% · Z3 75–85% · Z4 85–100% · Z5 100–110% · Z6 > 110%.\n\n"
            "A zone is derived from the interval's intensity and the FTP, and can be "
            "overridden per interval with the Z1–Z6 buttons above the timeline "
            "(the button of the selected interval's active zone is highlighted). "
            "Editing intensity or FTP re-derives the zone.")

    def about_repeats(self):
        QtWidgets.QMessageBox.information(
            self, "About repeats",
            "A repeat node is a child node of an interval and comes before its "
            "sub-intervals in the tree. It says how many times the interval "
            "together with its sub-intervals is repeated: the repeated unit is "
            "[interval, sub-interval, …] and its total span is unit × count.\n\n"
            "Add/remove repeat is available on the interval details page.")

    def about_tss(self):
        QtWidgets.QMessageBox.information(
            self, "About TSS / NP",
            "NP = (Σ p⁴·dt / T)^(1/4) over the fully expanded interval sequence.\n"
            "IF = NP / FTP.\n"
            "TSS = minutes × IF² × 60 / 105.")


def main():
    app = QtWidgets.QApplication(sys.argv)
    app.setStyle("Fusion")
    win = WorkoutEditor()
    win.show()

    if "--screenshot" in sys.argv:
        out = sys.argv[sys.argv.index("--screenshot") + 1]
        # select an interval that has a repeat and a sub-interval
        for iv in win.workout.intervals:
            if iv.has_subs and iv.repeat is not None:
                win.tree.setCurrentItem(win._find_item(iv))
                win._on_select()
                break
        win.grab().save(out)
        print(f"saved {out}")
        return
    sys.exit(app.exec())


if __name__ == "__main__":
    main()
