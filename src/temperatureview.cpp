/**
 * @file src/temperatureview.cpp
 * @brief 功能：绘制分路读数及按实际采样时间定位的趋势曲线。
 * @author Codex
 * @date 2026-12-24
 * CopyRight (C) Asmade
 */

#include "temperatureview.h"

#include <QElapsedTimer>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QVBoxLayout>

using namespace LightboardProtocol;

namespace{

enum PlotLimit_e{
    WINDOW_MS = 60000,
    Y_STEPS = 4,
    X_STEPS = 6,
    TENTHS_PER_DEGREE = 10
};

// 5V 样机空口在 2200 附近波动，保留其他超量程读数供诊断。
bool isOpenReading(const int32_t &value)
{
    constexpr int32_t center = 2200;
    constexpr int32_t margin = 20;

    return value>=center-margin && value<=center+margin;
}

QString sensorColor(const int32_t &index)
{
    static const char *const colors[SENSOR_COUNT] = {
        "#d67537", "#16877f", "#4279cf", "#9263bc"
    };

    return colors[index];
}

QString readingText(const int32_t &value, const bool &isRaw)
{
    if(value < 0){
        return "—";
    }
    if(isRaw){
        return QString::number(value);
    }
    return QString::number(value * 0.1, 'f', 1);
}

struct Sample_t{
    int64_t time;
    SensorValues values;
    bool hasGap;
};

}

class TrendPlot : public QWidget
{
public:
    explicit TrendPlot(QWidget *parent)
        : QWidget(parent)
    {
        setMinimumHeight(160);
        m_clock.start();
    }

    void clear();
    void append(const SensorValues &values, const int32_t &periodMs);
    void setSelection(const int32_t &index);
    bool isRaw() const;
    void breakTrend();

protected:
    void paintEvent(QPaintEvent *) override;

private:
    void updateScale();
    void drawAxes(QPainter &painter, const QRectF &plot);
    void drawSeries(QPainter &painter, const QRectF &plot,
                    const int32_t &index);

    QElapsedTimer m_clock;
    QVector<Sample_t> m_samples;
    int32_t m_selected = -1;
    int32_t m_bottom = 0;
    int32_t m_step = TENTHS_PER_DEGREE;
    bool m_isRaw = false;
    bool m_hasGap = true;
    bool m_hasData = false;
};

void TrendPlot::clear()
{
    m_samples.clear();
    m_isRaw = false;
    m_hasData = false;
    m_hasGap = true;
    update();
}

bool TrendPlot::isRaw() const
{
    return m_isRaw;
}

void TrendPlot::breakTrend()
{
    m_hasGap = true;
}

void TrendPlot::setSelection(const int32_t &index)
{
    m_selected = index;
    update();
}

/*
 * 按时间窗口丢弃过期样本，暂停和超时造成的间隔不连线。
 * @values：各路原始读数，负数表示该路无有效回复。
 * @periodMs：设定的采样周期，单位为毫秒。
 * 无返回值。
 */
void TrendPlot::append(const SensorValues &values, const int32_t &periodMs)
{
    const auto now = m_clock.elapsed();

    while(!m_samples.isEmpty() && now-m_samples.first().time>WINDOW_MS){
        m_samples.removeFirst();
    }
    if(!m_samples.isEmpty() && now-m_samples.last().time>periodMs*1.5){
        m_hasGap = true;
    }
    m_samples.append(Sample_t{now, values, m_hasGap});
    m_hasGap = false;
    updateScale();
    update();
}

/*
 * 窗口内存在超出协议范围的样本时，纵轴统一显示原始值。
 * 无返回值。
 */
void TrendPlot::updateScale()
{
    int32_t low  = UINT16_MAX;
    int32_t high = 0;

    for(const auto &sample : qAsConst(m_samples)){
        for(const auto &value : sample.values){
            if(value >= 0){
                low = qMin(low, value);
                high = qMax(high, value);
            }
        }
    }
    m_isRaw = (high > MAX_TENTHS);
    m_hasData = (low <= high);
    if(!m_hasData){
        return;
    }

    const int32_t unit = m_isRaw ? 1 : TENTHS_PER_DEGREE;
    const int32_t range = high - low + 2 * unit;
    const int32_t step = (range + Y_STEPS - 1) / Y_STEPS;

    m_step = qMax(2 * unit, ((step + unit - 1) / unit) * unit);
    m_bottom = qMax(0, (low + high - Y_STEPS * m_step) / 2);
    m_bottom = (m_bottom / unit) * unit;
}

void TrendPlot::drawAxes(QPainter &painter, const QRectF &plot)
{
    const QColor muted("#697c92");

    for(int32_t i = 0; i <= Y_STEPS; ++i){
        const auto y = plot.bottom() - i * plot.height() / Y_STEPS;
        const auto tick = readingText(m_bottom + i * m_step, m_isRaw);

        painter.setPen(QColor("#e3e8ed"));
        painter.drawLine(QPointF(plot.left(), y), QPointF(plot.right(), y));
        painter.setPen(muted);
        painter.drawText(QRectF(0, y - 10, plot.left() - 9, 20),
                         Qt::AlignVCenter | Qt::AlignRight, tick);
    }
    for(int32_t i = 0; i <= X_STEPS; ++i){
        const auto x = plot.left() + i * plot.width() / X_STEPS;
        const auto tick = i == X_STEPS ? QString("最新")
                        : QString("−%1s").arg((X_STEPS - i) * 10);

        painter.drawText(QRectF(x - 24, plot.bottom() + 7, 48, 20),
                         Qt::AlignCenter, tick);
    }
}

void TrendPlot::drawSeries(QPainter &painter, const QRectF &plot,
                           const int32_t &index)
{
    const QColor color(sensorColor(index));
    bool hasPrevious = false;
    QPointF previous;

    painter.setOpacity(m_selected<0 || m_selected==index ? 1.0 : 0.16);
    painter.setPen(QPen(color, 2.3, Qt::SolidLine, Qt::RoundCap));
    painter.setBrush(color);
    for(const auto &sample : qAsConst(m_samples)){
        const auto raw = sample.values[index];

        if(raw < 0){
            hasPrevious = false;
            continue;
        }

        const auto age = m_samples.last().time - sample.time;
        const auto x = plot.right() - plot.width() * age / WINDOW_MS;
        const auto y = plot.bottom() - plot.height() * (raw - m_bottom)
                       / (Y_STEPS * m_step);
        const QPointF point(x, y);

        if(hasPrevious && !sample.hasGap){
            painter.drawLine(previous, point);
        }else{
            painter.drawPoint(point);
        }
        previous = point;
        hasPrevious = true;
    }
    if(hasPrevious){
        painter.drawEllipse(previous, 2.5, 2.5);
    }
}

void TrendPlot::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    const QRectF plot = rect().adjusted(53, 12, -24, -30);
    auto font = painter.font();

    painter.setRenderHint(QPainter::Antialiasing);
    font.setPixelSize(12);
    painter.setFont(font);
    if(!m_hasData){
        const auto hint = m_samples.isEmpty() ? "等待采集温度数据"
                                              : "暂无有效读数";

        painter.setPen(QColor("#697c92"));
        painter.drawText(rect(), Qt::AlignCenter, hint);
        return;
    }
    drawAxes(painter, plot);
    for(int32_t i = 0; i < SENSOR_COUNT; ++i){
        drawSeries(painter, plot, i);
    }
}

TemperatureView::TemperatureView(QWidget *parent)
    : QWidget(parent)
{
    auto *layout   = new QVBoxLayout(this);
    auto *cards    = new QHBoxLayout;
    auto *title    = new QHBoxLayout;
    auto *lblTitle = new QLabel("温度趋势");

    layout->setContentsMargins(16, 16, 16, 15);
    layout->setSpacing(12);
    cards->setSpacing(12);
    for(int32_t i = 0; i < SENSOR_COUNT; ++i){
        cards->addWidget(createSensor(i), 1);
    }
    layout->addLayout(cards);
    lblTitle->setObjectName("title");
    m_lblScale = new QLabel;
    m_lblScale->setObjectName("lblScale");
    m_lblScale->setStyleSheet("color:#536378; font-size:13px");
    m_pbAll = new QPushButton;
    m_pbAll->setObjectName("plain");
    title->addWidget(lblTitle);
    title->addSpacing(10);
    title->addWidget(m_lblScale);
    title->addStretch();
    title->addWidget(m_pbAll);
    layout->addLayout(title);
    m_wigPlot = new TrendPlot(this);
    layout->addWidget(m_wigPlot, 1);
    connect(m_pbAll, &QPushButton::clicked, this, [this](){
        highlight(-1);
    });
    reset();
}

QWidget *TemperatureView::createSensor(const int32_t &index)
{
    auto &sensor = m_sensors[index];
    auto *pb = new QPushButton;
    auto *layout = new QVBoxLayout(pb);
    auto *title = new QHBoxLayout;
    auto *number = new QHBoxLayout;
    auto *lblName = new QLabel(QString("温度 %1").arg(index + 1));
    auto *lblDot = new QLabel("●");
    auto *lblAddress = new QLabel(QString("0x%1").arg(FIRST_SENSOR + index,
                                                      2, 16));
    const auto color = sensorColor(index);

    sensor.pbCard = pb;
    sensor.lblReading = new QLabel;
    sensor.lblUnit = new QLabel;
    pb->setObjectName(QString("pbSensor%1").arg(index + 1));
    pb->setMinimumWidth(148);
    pb->setCursor(Qt::PointingHandCursor);
    pb->setCheckable(true);
    pb->setStyleSheet(QString(
        "QPushButton {border:1px solid #dde4ec; border-radius:10px;"
        "min-height:96px; padding:0;}"
        "QPushButton:checked,QPushButton:hover {border-color:%1;"
        "background:#fafbfd;}").arg(color));
    layout->setContentsMargins(14, 10, 14, 10);
    lblDot->setStyleSheet("color:" + color);
    lblName->setStyleSheet("font-weight:600");
    lblAddress->setObjectName("muted");
    title->addWidget(lblDot);
    title->addWidget(lblName);
    title->addStretch();
    title->addWidget(lblAddress);
    layout->addLayout(title);
    sensor.lblReading->setObjectName(QString("lblTemp%1").arg(index + 1));
    sensor.lblUnit->setObjectName(QString("lblUnit%1").arg(index + 1));
    sensor.lblReading->setStyleSheet("font:600 30px 'Segoe UI'");
    number->addWidget(sensor.lblReading);
    number->addWidget(sensor.lblUnit);
    number->addStretch();
    layout->addLayout(number);
    for(auto *lbl : pb->findChildren<QLabel *>()){
        lbl->setAttribute(Qt::WA_TransparentForMouseEvents);
    }
    connect(pb, &QPushButton::clicked, this, [this, index](){
        highlight(index == m_selected ? -1 : index);
    });
    return pb;
}

void TemperatureView::highlight(const int32_t &index)
{
    m_selected = index;
    for(int32_t i = 0; i < SENSOR_COUNT; ++i){
        m_sensors[i].pbCard->setChecked(index == i);
    }
    m_pbAll->setText(index < 0 ? "点击上方读数突出曲线" : "显示全部曲线");
    m_pbAll->setEnabled(index >= 0);
    m_wigPlot->setSelection(index);
}

void TemperatureView::reset()
{
    highlight(-1);
    for(auto &sensor : m_sensors){
        sensor.wasOpen = false;
        sensor.lblReading->setText("—");
        sensor.lblUnit->clear();
        sensor.pbCard->setToolTip({});
        sensor.pbCard->setAccessibleName({});
    }
    m_lblScale->setText("最近 60 秒");
    m_wigPlot->clear();
}

void TemperatureView::breakTrend()
{
    m_wigPlot->breakTrend();
}

void TemperatureView::renderSensor(const int32_t &index, const int32_t &value,
                                   const QString &unit, const QString &tip)
{
    auto &sensor = m_sensors[index];
    const auto text = readingText(value, value > MAX_TENTHS);
    const bool hasError = (value<0 || value>MAX_TENTHS) && !sensor.wasOpen;

    sensor.lblReading->setText(text);
    sensor.lblUnit->setText(unit);
    sensor.lblUnit->setStyleSheet(hasError ? "color:#b65720"
                                          : "color:#607489");
    sensor.pbCard->setToolTip(tip);
    sensor.pbCard->setAccessibleName(QString("温度 %1，%2 %3")
                                     .arg(index + 1).arg(text, unit));
}

/*
 * 每路连续两次命中空口区间才确认未接入，首次命中即停止绘图。
 * @values：原始读数，通信失败为负数。
 * @periodMs：采样周期，单位为毫秒。
 * 返回本轮空口、待确认和超量程状态。
 */
SensorSummary_t TemperatureView::append(const SensorValues &values,
                                        const int32_t &periodMs)
{
    auto plotValues = values;
    SensorSummary_t summary;

    for(int32_t i = 0; i < SENSOR_COUNT; ++i){
        auto &sensor = m_sensors[i];
        const auto value = values[i];
        const auto tip = QString("原始值 %1").arg(value);
        const bool wasOpen = sensor.wasOpen;

        sensor.wasOpen = isOpenReading(value);
        if(sensor.wasOpen){
            plotValues[i] = -1;
            if(wasOpen){
                ++summary.missing;
            }else{
                summary.isChecking = true;
            }
            renderSensor(i, -1, wasOpen ? "未接入传感器" : "检测中",
                         tip + "，按空口特征判断，请核对接线");
        }else if(value < 0){
            renderSensor(i, value, "读取失败", "请检查通信日志");
        }else if(value > MAX_TENTHS){
            summary.hasOutlier = true;
            renderSensor(i, value, "原始值", tip);
        }else{
            renderSensor(i, value, "°C", tip);
        }
    }
    m_wigPlot->append(plotValues, periodMs);
    m_lblScale->setText(m_wigPlot->isRaw() ? "最近 60 秒 · 原始值"
                                           : "最近 60 秒 · °C");
    return summary;
}
