/**
 * @file src/temperatureview.h
 * @brief 功能：声明四路温度读数及最近一分钟的趋势视图。
 * @author Codex
 * @date 2026-12-24
 * CopyRight (C) Asmade
 */

#ifndef TEMPERATUREVIEW_H
#define TEMPERATUREVIEW_H

#include "lightboardprotocol.h"

#include <QWidget>

class QLabel;
class QPushButton;
class TrendPlot;

using SensorValues = std::array<int32_t, LightboardProtocol::SENSOR_COUNT>;

class TemperatureView : public QWidget
{
    Q_OBJECT

public:
    explicit TemperatureView(QWidget *parent);
    void reset();
    void append(const SensorValues &values, const int32_t &periodMs);
    void breakTrend();

private:
    QWidget *createSensor(const int32_t &index);
    void highlight(const int32_t &index);

    struct SensorWidgets_t{
        QPushButton *pbCard;
        QLabel *lblReading;
        QLabel *lblUnit;
    };

    std::array<SensorWidgets_t, LightboardProtocol::SENSOR_COUNT> m_sensors;
    QLabel *m_lblScale;
    QPushButton *m_pbAll;
    TrendPlot *m_wigPlot;
    int32_t m_selected = -1;
};

#endif
