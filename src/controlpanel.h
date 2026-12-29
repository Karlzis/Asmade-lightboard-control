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
#include "temperatureview.h"

class QComboBox;
class QLabel;
class QPushButton;
class QTextEdit;
class QSerialPort;
class SimulatedBoard;
class DiagnosticView;
class StatusMonitor;

class ControlPanel : public QWidget
{
    Q_OBJECT

public:
    ControlPanel();

private:
    enum View_e{
        LIGHTING,
        TEMPERATURE,
        DIAGNOSTICS,
        STATUS
    };

    QWidget *createHeader();
    QWidget *createDevice();
    QWidget *createActions();
    QWidget *createSampling();
    QWidget *createDiagnosticInfo();
    void showView(const View_e &view);
    void resetDiagnostics();
    void onReadDiagnostics();
    void finishDiagnostics(const QStringList &errors);
    void startSampling();
    void stopSampling();
    void onSample();
    void finishSample(const QStringList &errors);
    QWidget *createChannels();
    QWidget *createLog();
    void bindSession();
    void scanPorts();
    void openDevice();
    void openSimulation(const QString &port);
    int32_t openSerial(const QString &port);
    void closeSerial();
    void serialFailure(const QString &reason);
    void closeDevice();
    void updateControls();
    void onValue(int address, int value);
    void onDone(const QStringList &errors);
    void onTrace(const QString &type, const QString &message,
                 const QByteArray &bytes = {});
    void showHelp();
    void showStatus(const QString &text, const bool &isError);

    BoardSession m_session;
    BoardOptions_t m_options;
    QSerialPort *m_serial = nullptr;
    bool m_hasTwoStops = false;
    bool m_isSimulated = true;
    SimulatedBoard *m_board = nullptr;
    bool m_isFiveVolt = false;
    bool m_isConnected = false;
    bool m_isSaving = false;
    int32_t m_unknown = 0;
    View_e m_view = LIGHTING;
    bool m_isSampling = false;
    bool m_isPaused = false;
    QTimer m_poll;
    SensorValues m_readings;
    TemperatureView *m_wigTemperature;
    QWidget *m_wigSampling;
    StatusMonitor *m_wigStatus;
    QPushButton *m_pbStatus;
    QPushButton *m_pbStatusRead;
    QPushButton *m_pbLighting;
    QPushButton *m_pbMonitoring;
    QPushButton *m_pbSample;
    QPushButton *m_pbPause;
    QComboBox *m_cbPeriod;
    QLabel *m_lblLast;
    QLabel *m_lblSampling;
    DiagnosticView *m_wigDiagnostics;
    QWidget *m_wigDiagnosticInfo;
    QPushButton *m_pbDiagnostics;
    QPushButton *m_pbDiagnose;
    QLabel *m_lblDiagCount;
    QLabel *m_lblDiagTime;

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
