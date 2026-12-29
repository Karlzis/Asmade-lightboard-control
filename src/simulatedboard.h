/**
 * @file src/simulatedboard.h
 * @brief 功能：声明按板卡和端口独立保存参数的离线设备。
 * @author Codex
 * @date 2026-12-24
 * CopyRight (C) Asmade
 */

#ifndef SIMULATEDBOARD_H
#define SIMULATEDBOARD_H

#include <QObject>
#include <stdint.h>

class SimulatedBoard : public QObject
{
    Q_OBJECT

public:
    enum Fault_e{
        NONE,
        TIMEOUT,
        BAD_CRC
    };

    SimulatedBoard(const bool &isFiveVolt, const QString &port,
                   QObject *parent);
    void setFault(const Fault_e &fault);
    void setBoardStatus(const uint16_t &status);

public slots:
    void onSend(const QByteArray &bytes);

signals:
    void sigBytes(const QByteArray &bytes);
    void sigFailure(const QString &message);

private:
    int32_t store();
    void replyTemperature(const int32_t &address);
    void replyDiagnostic(const int32_t &address);

    bool m_isFiveVolt;
    QString m_key;
    QByteArray m_registers;
    Fault_e m_fault = NONE;
    uint16_t m_boardStatus = 0;
};

#endif
