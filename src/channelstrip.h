/**
 * @file src/channelstrip.h
 * @brief 功能：声明单路亮度预览、确认状态及开关控件。
 * @author Codex
 * @date 2026-12-24
 * CopyRight (C) Asmade
 */

#ifndef CHANNELSTRIP_H
#define CHANNELSTRIP_H

#include <QWidget>
#include <stdint.h>

class QLabel;
class QPushButton;
class QSlider;
class QSpinBox;

class ChannelStrip : public QWidget
{
    Q_OBJECT

public:
    ChannelStrip(const int32_t &channel, QWidget *parent);
    void reset(const bool &canSwitch);
    void setLevel(const int32_t &level);
    void setPower(const int32_t &power);

signals:
    void sigLevel(int value);
    void sigPower(bool isOn);

private:
    void preview(const int32_t &value);
    void submit();
    void updateAppearance();

    int32_t m_level = -1;
    int32_t m_power = -1;
    bool m_canSwitch = true;
    QLabel *m_lblName;
    QLabel *m_lblPercent;
    QSlider *m_sldLevel;
    QSpinBox *m_sbLevel;
    QPushButton *m_pbPower;
};

#endif
