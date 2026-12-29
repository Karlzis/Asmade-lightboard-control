/**
 * @file src/boardsession.h
 * @brief 功能：声明控制板的顺序读写、回读校验及超时处理。
 * @author Codex
 * @date 2026-12-24
 * CopyRight (C) Asmade
 */

#ifndef BOARDSESSION_H
#define BOARDSESSION_H

#include "lightboardprotocol.h"

#include <QQueue>
#include <QStringList>
#include <QTimer>

struct BoardOptions_t{
    bool isFiveVolt  = false;
    bool isActiveLow = false;
    uint8_t saveByte = 0;
    int32_t timeout  = 500;
    bool isHighFirst = false;
    bool isSerial = false;
};

class BoardSession : public QObject
{
    Q_OBJECT

public:
    void start(const BoardOptions_t &options, const bool &canReadLights = true);
    void stop();
    bool isBusy() const;
    void readAll();
    void readTemperatures();
    void readDiagnostics();
    void readBoardStatus();
    void cancelTemperatures();
    void setLevel(const int32_t &address, const int32_t &value);
    void setAll(const int32_t &value);
    void setSwitches(const uint8_t &mask, const bool &isOn);
    void save();

public slots:
    void onBytes(const QByteArray &bytes);
    void onFailure(const QString &message);

signals:
    void sigSend(const QByteArray &bytes);
    void sigTrace(const QString &type, const QString &message,
                  const QByteArray &bytes);
    void sigValue(int address, int value);
    void sigTemperature(int index, int reading);
    void sigDiagnostic(int address, int reading);
    void sigBusy(bool isBusy);
    void sigDone(const QStringList &errors);

private:
    enum Step_e{
        READ,
        MODIFY,
        WRITE,
        VERIFY,
        SAVE
    };

    struct Task_t{
        Step_e step;
        int32_t address;
        uint8_t value;
        uint8_t mask;
    };

    bool canStart() const;
    void begin();
    void sendNext();
    void onSendReady();
    void accept(const uint8_t &value);
    void finishTask();
    void onTimeout();

    bool m_isOpen = false;
    bool m_hasRetried = false;
    QTimer m_gap;
    BoardOptions_t m_options;
    QQueue<Task_t> m_tasks;
    QTimer m_timer;
    LightboardProtocol::Frame m_request = {};
    QByteArray m_buffer;
    QStringList m_errors;
};

#endif
