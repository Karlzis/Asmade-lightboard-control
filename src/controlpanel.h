/**
 * @file src/controlpanel.h
 * @brief 功能：声明灯光控制台的设备选择、调光与日志界面。
 * @author Codex
 * @date 2026-12-24
 * CopyRight (C) Asmade
 */

#ifndef CONTROLPANEL_H
#define CONTROLPANEL_H

#include "boardsession.h"
#include "channelstrip.h"

class QComboBox;
class QLabel;
class QPushButton;
class QTextEdit;
class SimulatedBoard;

class ControlPanel : public QWidget
{
    Q_OBJECT

public:
    ControlPanel();

private:
    QWidget *createHeader();
    QWidget *createDevice();
    QWidget *createActions();
    QWidget *createChannels();
    QWidget *createLog();
    void bindSession();
    void scanPorts();
    void openDevice();
    void closeDevice();
    void updateControls();
    void onValue(int address, int value);
    void onDone(const QStringList &errors);
    void onTrace(const QString &type, const QString &message,
                 const QByteArray &bytes = {});
    void showHelp();
    void showStatus(const QString &text, const bool &isError);

    BoardSession m_session;
    SimulatedBoard *m_board = nullptr;
    bool m_isFiveVolt = false;
    bool m_isConnected = false;
    bool m_isSaving = false;
    int32_t m_unknown = 0;

    std::array<ChannelStrip *, LightboardProtocol::CHANNEL_COUNT> m_channels;
    QComboBox *m_cbPort;
    QPushButton *m_pbConnect;
    QPushButton *m_pbScan;
    QPushButton *m_pbFive;
    QPushButton *m_pbFull;
    QPushButton *m_pbOn;
    QPushButton *m_pbOff;
    QPushButton *m_pbSave;
    QPushButton *m_pbRead;
    QWidget *m_wigActions;
    QWidget *m_wigChannels;
    QLabel *m_lblStatus;
    QLabel *m_lblConnection;
    QTextEdit *m_teLog;
};

#endif
