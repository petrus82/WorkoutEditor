module;
#include <QObject>
#include <QWidget>
#include <QAbstractItemView>
#include <QGraphicsScene>
#include <QGraphicsView>

export module workoutview;
import std;
import workoutcommon;
import workoutmodel;
import workoutlib;

using namespace Colors;
using namespace Workouts;
export class WorkoutView : public QWidget 
{
    Q_OBJECT
public:
    explicit WorkoutView(Workout *workout, QWidget *parent) 
    : QWidget(parent), m_workout(workout) 
    {}

void setMaxPower(double watts)
{
    m_maxPower = qMax(10.0, watts);
    update();
}

void setPowerStep(double watts)
{
    m_powerStep = qMax(10.0, watts);
    update();
}

void setMaxDuration(double minutes)
{
    m_maxDuration = qMax(10.0, qRound(minutes / m_durationStep) * m_durationStep);
    update();
}

void setDurationStep(double minutes)
{
    m_durationStep = qMax(10.0, minutes);
    update();
}

QRectF plotArea() const
{
    return QRectF(m_margin, 5,
                  width()  - m_margin - 10,
                  height() - m_margin - 5);
}

double getX (double minutes) const
{
    const QRectF rect = plotArea();
    return rect.left() + rect.width() * minutes / m_maxDuration;
}

double getY (double watts) const
{
    const QRectF rect = plotArea();
    return rect.bottom() - rect.height() * watts / m_maxPower;
}

protected:
void paintEvent(QPaintEvent *) override
{
    QPainter painter(this);
    const QRectF rect = plotArea();

    // background
    painter.fillRect(QRectF(this->rect()), palette().base());

    // frame of the plot area
    painter.setPen(QPen(palette().mid().color(), 1));
    painter.setBrush(Qt::NoBrush);
    painter.drawRect(rect);

    // ---- y axis: watts ticks every powerStep() ----
    painter.setPen(Qt::gray);
    for (double watts = 0; watts <= m_maxPower + 0.5; watts += m_powerStep)
    {
        const double y = getY(watts);
        painter.drawLine(QPointF(rect.left(), y), QPointF(rect.right(), y));
        painter.drawText(QRectF(0, y - 8, m_margin - 6, 16),
                   Qt::AlignRight | Qt::AlignVCenter,
                   QString::number(int(watts)));
    }

    // ---- x axis: minute ticks every durationStep() ----
    for (double minute = 0; minute <= m_maxDuration + 0.5; minute += m_durationStep)
    {
        const double x = getX(minute);
        painter.drawLine(QPointF(x, rect.top()), QPointF(x, rect.bottom()));
        painter.drawText(QRectF(x - 25, rect.bottom() + 4, 50, m_margin - 10),
                   Qt::AlignHCenter | Qt::AlignTop,
                   QString::number(int(minute)));
    }

    // ---- intervals as filled boxes ----
    double xStart = 0;
    for (const auto &interval : *m_workout)
    {
        for (const auto &subInterval : interval)
        {
            double minutes = subInterval.getDuration().count() / 60.0;
            const double watt = *subInterval.getIntensity().getWatts();
            quint16 pwZone = *subInterval.getIntensity().getPowerZone(Level::Low);
            const double x0 = getX(xStart);
            const double x1 = getX(xStart + minutes);
            const double yTop = getY(watt);
            painter.setPen(Qt::lightGray);
            painter.setBrush(zoneColors.at(pwZone));
            painter.drawRect(QRectF(x0, yTop, x1 - x0, getY(0) - yTop));
            xStart += minutes;
        }
    }
}

private:
    Workout *m_workout;

    double m_maxPower {500.0};
    double m_powerStep {50.0};
    double m_maxDuration {90.0};
    double m_durationStep {10.0};
    qint16 m_margin {50};
};
#include "workoutview.moc"