/**
 * @file src/statusmonitor.h
 * @brief 功能：声明 24V 板 P17 只读监测、电压估算与报警提示。
 * @author Codex
 * @date 2026-12-29
 * CopyRight (C) Asmade
 */

#ifndef STATUSMONITOR_H
#define STATUSMONITOR_H

#include <QString>
#include <QTimer>
#include <QWidget>
#include <array>
#include <stdint.h>

class QComboBox;
class QFrame;
class QLabel;
class QPushButton;
class QTableWidget;

class StatusMonitor : public QWidget
{
    Q_OBJECT

public:
    explicit StatusMonitor(QWidget *parent);
    QWidget *controls() const;
    void reset(const bool &isSimulated, const bool &isConnected);
    void setMonitoring(const bool &isActive);
    void onReading(const int32_t &value);

signals:
    void sigRead();
    void sigActivity(bool isActive);
    void sigSimulation(uint16_t value);
    void sigEvent(const QString &message, bool isAlert);

private:
    enum Limit_e{
        BIT_COUNT = 12,
        ALARM_COUNT = 3,
        HISTORY_SIZE = 50,
        PERIOD_MS = 1000,
        UNSET = -1,
        NO_SAMPLE = -2
    };

    using Codes = std::array<int32_t, ALARM_COUNT>;

    struct Event_t{
        QString name;
        bool isAlert;
    };

    void createControls();
    void createSummary();
    void createHistory();
    void onRequestReading();
    void onConfigure();
    void render(const int32_t &value, const Event_t &event);
    void addEvent(const QString &time, const Event_t &event,
                  const int32_t &value);
    Event_t describe(const int32_t &value) const;

    QTimer m_timer;
    bool m_isSimulated = false;
    bool m_isConnected = false;
    int32_t m_last = NO_SAMPLE;
    int32_t m_previous = UNSET;
    Codes m_codes = {};
    QFrame *m_frmControls;
    QComboBox *m_cbScenario;
    QPushButton *m_pbConfigure;
    QPushButton *m_pbPause;
    QFrame *m_frmBanner;
    QLabel *m_lblVoltage;
    QLabel *m_lblEvent;
    QLabel *m_lblDetail;
    QLabel *m_lblWord;
    QLabel *m_lblTime;
    std::array<QLabel *, BIT_COUNT> m_bits;
    QTableWidget *m_twHistory;
};

#endif
