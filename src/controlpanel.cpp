/**
 * @file src/controlpanel.cpp
 * @brief 功能：连接板卡会话，更新调光面板和通信记录。
 * @author Codex
 * @date 2026-12-24
 * CopyRight (C) Asmade
 */

#include "controlpanel.h"
#include "diagnosticview.h"
#include "panelstyle.h"
#include "simulatedboard.h"
#include "statusmonitor.h"

#include <QComboBox>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSerialPortInfo>
#include <QTextEdit>
#include <QTime>
#include <QVBoxLayout>

using namespace LightboardProtocol;

ControlPanel::ControlPanel()
{
    auto *root   = new QVBoxLayout(this);
    auto *saBody = new QScrollArea;
    auto *page   = new QWidget;
    auto *layout = new QVBoxLayout(page);
    auto *row    = new QHBoxLayout;
    auto *side   = new QVBoxLayout;
    auto *device = createDevice();

    setWindowTitle("ASMADE 卓兴 · 灯光控制台");
    setStyleSheet(panelStyle());
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);
    root->addWidget(createHeader());
    root->addWidget(saBody, 1);
    saBody->setWidgetResizable(true);
    page->setObjectName("page");
    layout->setContentsMargins(26, 14, 26, 14);
    layout->setSpacing(14);
    row->setSpacing(14);
    side->setSpacing(14);
    device->setFixedWidth(266);
    side->addWidget(device, 5);
    m_wigActions = createActions();
    side->addWidget(m_wigActions, 4);
    m_wigSampling = createSampling();
    side->addWidget(m_wigSampling, 4);
    m_wigDiagnosticInfo = createDiagnosticInfo();
    side->addWidget(m_wigDiagnosticInfo, 4);
    m_wigStatus = new StatusMonitor(this);
    side->addWidget(m_wigStatus->controls(), 4);
    row->addLayout(side);
    row->addWidget(createChannels(), 1);
    layout->addLayout(row, 1);
    layout->addWidget(createLog());
    saBody->setWidget(page);
    bindSession();
    scanPorts();
    openDevice();
}

void ControlPanel::bindSession()
{
    connect(m_pbScan, &QPushButton::clicked, this, [this](){
        scanPorts();
    });
    connect(m_pbConnect, &QPushButton::clicked, this, [this](){
        if(m_isConnected){
            closeDevice();
        }else{
            openDevice();
        }
    });
    connect(m_pbFive, &QPushButton::toggled, this, [this](bool isFive){
        const bool isOpen = m_isConnected;

        closeDevice();
        m_isFiveVolt = isFive;
        m_view = LIGHTING;
        updateControls();
        if(isOpen){
            openDevice();
        }
    });
    connect(m_cbPort, qOverload<int>(&QComboBox::activated),
            this, [this](){
        if(m_isConnected){
            closeDevice();
            openDevice();
        }
    });
    connect(m_pbRead, &QPushButton::clicked, this, [this](){
        m_session.readAll();
    });
    connect(m_pbSave, &QPushButton::clicked, this, [this](){
        if(!m_isSimulated){
            const auto prompt = QString("将当前参数写入板载存储器？\n"
                                        "保存指令数据为 0x%1。")
                                .arg(m_options.saveByte, 2, 16, QChar('0'));

            if(QMessageBox::question(this, "保存参数", prompt,
                QMessageBox::Yes | QMessageBox::No,
                QMessageBox::No) != QMessageBox::Yes || !m_isConnected){
                return;
            }
        }
        m_isSaving = true;
        m_session.save();
    });
    connect(&m_session, &BoardSession::sigBusy, this, [this](bool isBusy){
        updateControls();
        if(isBusy && !m_isSampling && m_view!=STATUS){
            showStatus("正在通信…", false);
        }
    });
    connect(&m_session, &BoardSession::sigTrace, this, &ControlPanel::onTrace);
    connect(&m_session, &BoardSession::sigValue, this, &ControlPanel::onValue);
    connect(&m_session, &BoardSession::sigTemperature,
            this, [this](int index, int value){
        m_readings[index] = value;
    });
    connect(&m_session, &BoardSession::sigDone, this, &ControlPanel::onDone);
    connect(&m_session, &BoardSession::sigDiagnostic,
            this, [this](int address, int value){
        if(address == BOARD_STATUS){
            m_wigStatus->onReading(value);
        }else{
            m_wigDiagnostics->onReading(address, value);
        }
    });
    connect(m_wigStatus, &StatusMonitor::sigRead,
            &m_session, &BoardSession::readBoardStatus);
    connect(m_wigStatus, &StatusMonitor::sigActivity, this,
            [this](bool isActive){
        showStatus(isActive ? "每秒读取 P17" : "已暂停自动读取", false);
    });
    connect(m_wigStatus, &StatusMonitor::sigEvent, this,
            [this](const QString &text, bool isAlert){
        onTrace(isAlert ? "提醒" : "系统", text);
    });
}

void ControlPanel::scanPorts()
{
    const auto selection = m_cbPort->currentText();

    m_cbPort->clear();
    if(!m_isConnected){
        m_wigStatus->reset(m_isSimulated, false);
    }
    if(m_isSimulated){
        m_cbPort->addItems({"COM3", "COM5", "COM8"});
        onTrace("系统", "可用模拟串口 COM3、COM5、COM8");
    }else{
        const auto ports = QSerialPortInfo::availablePorts();

        for(const auto &port : ports){
            m_cbPort->addItem(port.portName());
        }
        const auto text = ports.isEmpty() ? "未发现串口，请接入后重新扫描"
                                          : "选择串口后点击连接设备";

        showStatus(text, ports.isEmpty());
        onTrace("系统", text);
    }
    m_cbPort->setCurrentText(selection);
    updateControls();
}

void ControlPanel::openDevice()
{
    const auto port  = m_cbPort->currentText();
    const auto model = m_isFiveVolt ? "5V" : "24V";

    if(port.isEmpty() || m_isConnected){
        return;
    }
    if(m_isSimulated){
        openSimulation(port);
    }else if(openSerial(port) != 0){
        return;
    }
    m_isConnected = true;
    m_wigStatus->reset(m_isSimulated, true);
    m_unknown = (1 << SWITCH_ADDRESS) - 1;
    onTrace("系统", QString("已连接 %1 %2 · %3 · 115200 bps")
            .arg(model, m_isSimulated ? "模拟控制板" : "实板", port));
    const BoardOptions_t simulation{m_isFiveVolt};

    m_session.start(m_isSimulated ? simulation : m_options, m_view==LIGHTING);
    if(m_view == STATUS){
        m_wigStatus->setMonitoring(true);
    }else if(m_view == TEMPERATURE){
        startSampling();
    }else if(m_view == DIAGNOSTICS){
        showStatus("点击读取诊断，获取本次数据", false);
    }
}

void ControlPanel::openSimulation(const QString &port)
{
    m_board = new SimulatedBoard(m_isFiveVolt, port, this);
    connect(m_wigStatus, &StatusMonitor::sigSimulation,
            m_board, &SimulatedBoard::setBoardStatus);
    connect(&m_session, &BoardSession::sigSend,
            m_board, &SimulatedBoard::onSend);
    connect(m_board, &SimulatedBoard::sigBytes,
            &m_session, &BoardSession::onBytes);
    connect(m_board, &SimulatedBoard::sigFailure,
            &m_session, &BoardSession::onFailure);
}

void ControlPanel::closeDevice()
{
    if(m_isConnected){
        onTrace("系统", "设备已断开");
    }
    m_isSaving = false;
    m_isConnected = false;
    m_wigStatus->reset(m_isSimulated, false);
    stopSampling();
    resetDiagnostics();
    m_session.stop();
    closeSerial();
    delete m_board;
    m_board = nullptr;
    showStatus("请连接设备", false);
}

/*
 * 仅在对应板型和页面轮询温度或状态。5V 诊断页仅响应手动读取。
 * @view：要显示的页面。
 * 无返回值。
 */
void ControlPanel::showView(const View_e &view)
{
    const bool isFiveOnly = (view==TEMPERATURE || view==DIAGNOSTICS);

    if(view==m_view || (isFiveOnly && !m_isFiveVolt)
        || (view==STATUS && m_isFiveVolt)
        || (m_session.isBusy() && m_view!=TEMPERATURE)){
        updateControls();
        return;
    }
    if(m_view == STATUS){
        m_wigStatus->setMonitoring(false);
    }else if(m_view == TEMPERATURE){
        stopSampling();
    }else if(m_view == DIAGNOSTICS){
        resetDiagnostics();
    }
    m_view = view;
    if(!m_isConnected){
        showStatus("请连接设备", false);
    }else if(view == STATUS){
        m_wigStatus->setMonitoring(true);
    }else if(view == TEMPERATURE){
        startSampling();
    }else if(view == DIAGNOSTICS){
        showStatus("点击读取诊断，获取本次数据", false);
    }else if(m_unknown == (1 << SWITCH_ADDRESS) - 1){
        m_session.readAll();
    }else{
        const bool hasError = (m_unknown != 0);

        showStatus(hasError ? "请重新读取全部" : "已返回调光", hasError);
    }
    updateControls();
}

void ControlPanel::resetDiagnostics()
{
    m_wigDiagnostics->clear();
    m_lblDiagTime->setText("--:--:--");
    m_lblDiagCount->setText("未读取");
}

void ControlPanel::onReadDiagnostics()
{
    if(!m_isConnected || m_view!=DIAGNOSTICS || m_session.isBusy()){
        return;
    }
    resetDiagnostics();
    m_lblDiagCount->setText("读取中…");
    m_session.readDiagnostics();
}

void ControlPanel::finishDiagnostics(const QStringList &errors)
{
    const int32_t count = m_wigDiagnostics->count();
    const auto text = errors.isEmpty()
        ? QString(m_isSimulated ? "模拟诊断读取完成" : "诊断读取完成")
        : QString("%1 项读取失败，请查看日志").arg(errors.size());

    m_lblDiagTime->setText(QTime::currentTime().toString("HH:mm:ss"));
    m_lblDiagCount->setText(QString("%1 / %2 项")
                            .arg(count - errors.size()).arg(count));
    showStatus(text, !errors.isEmpty());
    onTrace("系统", text);
}

void ControlPanel::updateControls()
{
    const bool isReady = m_isConnected && !m_session.isBusy();
    const bool canSelect = m_isSimulated || !m_isConnected;
    const bool hasReply = (m_unknown != (1 << SWITCH_ADDRESS) - 1);
    const bool isLighting = (m_view == LIGHTING);
    const bool isMonitoring = (m_view == TEMPERATURE);
    const bool isDiagnostic = (m_view == DIAGNOSTICS);
    const bool isStatus = (m_view == STATUS);
    const bool canNavigate = !m_session.isBusy() || isMonitoring;

    m_pbStatus->setVisible(!m_isFiveVolt);
    m_pbStatus->setChecked(isStatus);
    m_pbStatus->setEnabled(canNavigate);
    m_pbStatusRead->setVisible(isStatus);
    m_pbStatusRead->setEnabled(isStatus && isReady);
    m_wigStatus->setVisible(isStatus);
    m_wigStatus->controls()->setVisible(isStatus);
    m_pbMonitoring->setVisible(m_isFiveVolt);
    m_pbDiagnostics->setVisible(m_isFiveVolt);
    m_pbLighting->setChecked(isLighting);
    m_pbMonitoring->setChecked(isMonitoring);
    m_pbDiagnostics->setChecked(isDiagnostic);
    m_pbLighting->setEnabled(canNavigate);
    m_pbMonitoring->setEnabled(canNavigate);
    m_pbDiagnostics->setEnabled(canNavigate);
    m_pbSample->setVisible(isMonitoring);
    m_pbSample->setEnabled(isReady && isMonitoring);
    m_pbPause->setEnabled(m_isConnected && isMonitoring);
    m_pbDiagnose->setVisible(isDiagnostic);
    m_pbDiagnose->setEnabled(isReady && isDiagnostic);
    m_pbRead->setVisible(isLighting);
    m_pbSave->setVisible(isLighting);
    m_wigSampling->setVisible(isMonitoring);
    m_wigTemperature->setVisible(isMonitoring);
    m_wigDiagnosticInfo->setVisible(isDiagnostic);
    m_wigDiagnostics->setVisible(isDiagnostic);
    m_wigActions->setVisible(isLighting);
    m_wigChannels->setVisible(isLighting);
    m_pbFive->setEnabled(canSelect);
    m_pbFull->setEnabled(canSelect);
    m_cbPort->setEnabled(canSelect);
    m_pbScan->setEnabled(canSelect);
    m_lblConnection->setText(m_isConnected ? "●  已连接" : "○  未连接");
    m_lblConnection->setStyleSheet(m_isConnected ? "color:#19805c"
                                                 : "color:#7c8998");
    m_pbConnect->setText(m_isConnected ? "断开连接" : "连接设备");
    m_pbConnect->setEnabled(m_cbPort->count() > 0);
    m_pbOn->setText(m_isFiveVolt ? "后四路开启" : "全部开启");
    m_pbOff->setText(m_isFiveVolt ? "后四路关闭" : "全部关闭");
    m_pbSave->setEnabled(isLighting && isReady && m_unknown==0);
    m_pbRead->setEnabled(isLighting && isReady);
    m_wigActions->setEnabled(isLighting && isReady && hasReply);
    m_wigChannels->setEnabled(isLighting && isReady && hasReply);
    if(!m_isConnected){
        for(int32_t i = 0; i < CHANNEL_COUNT; ++i){
            m_channels[i]->reset(!m_isFiveVolt || i>=CHANNEL_COUNT/2);
        }
    }
}

void ControlPanel::onValue(int address, int value)
{
    const int32_t bit = 1 << (address - FIRST_CHANNEL);

    if(value < 0){
        m_unknown |= bit;
    }else{
        m_unknown &= ~bit;
    }
    if(address == SWITCH_ADDRESS){
        for(int32_t i = 0; i < CHANNEL_COUNT; ++i){
            m_channels[i]->setPower(value < 0 ? -1 : ((value >> i) & 1));
        }
    }else{
        m_channels[address - FIRST_CHANNEL]->setLevel(value);
    }
}

void ControlPanel::onDone(const QStringList &errors)
{
    if(m_view == STATUS){
        return;
    }
    if(m_view == DIAGNOSTICS){
        finishDiagnostics(errors);
        return;
    }
    if(m_isSampling){
        finishSample(errors);
        return;
    }
    const auto saved = m_isSimulated ? "参数已保存到本机" : "板卡已确认保存";
    QString status = m_isSaving ? saved : "已同步";

    if(!errors.isEmpty()){
        status = errors.size() == 1 ? errors.first()
                 : QString("%1 项未确认，请查看通信日志").arg(errors.size());
    }else if(m_unknown != 0){
        status = "仍有未确认项，请读取全部";
    }
    m_isSaving = false;
    showStatus(status, !errors.isEmpty() || m_unknown!=0);
    onTrace("系统", status);
}

void ControlPanel::showStatus(const QString &text, const bool &isError)
{
    m_lblStatus->setText(text);
    m_lblStatus->setToolTip(text);
    m_lblStatus->setStyleSheet(isError ? "color:#b04423" : "color:#607489");
}

/*
 * 以文本形式记录全部收发数据，避免错误消息被当作富文本。
 * @type：记录类别。
 * @message：操作或错误描述。
 * @bytes：原始报文。
 * 无返回值。
 */
void ControlPanel::onTrace(const QString &type, const QString &message,
                           const QByteArray &bytes)
{
    const auto time = QTime::currentTime().toString("HH:mm:ss.zzz");
    const auto hex  = QString::fromLatin1(bytes.toHex(' ').toUpper());
    const auto color = type == "接收" ? "#168361"
                     : type == "发送" ? "#c05e22"
                     : (type=="错误" || type=="提醒") ? "#c53519" : "#536378";

    m_teLog->append(QString("<span style='color:#74869b'>%1</span>"
                            "　<b style='color:%2'>%3</b>　%4　"
                            "<span style='font-family:Consolas'>%5</span>")
                    .arg(time, color, type, message.toHtmlEscaped(), hex));
    auto *bar = m_teLog->verticalScrollBar();

    bar->setValue(bar->maximum());
}

void ControlPanel::showHelp()
{
    QMessageBox::information(this, "使用说明",
        "右上角切换模式。实板模式下选择型号和串口，确认板卡参数后连接。"
        "更换设备前请先断开。\n\n"
        "模拟模式不访问真实串口，切换型号或端口会重新载入已保存的参数。\n\n"
        "拖动滑块后松开提交，或输入 0～255 后回车。统一亮度仅在点击应用后生效。"
        "5V 前四路仅调光，调至 0 可熄灭。\n\n"
        "5V 选择温度监控可查看四路读数。暂停后可手动读取。"
        "点击读数突出曲线，返回调光停止采集。超出协议范围时显示原始值。"
        "连续两次读到 2180～2220 时推定未接入，原始值可在日志中查看。\n\n"
        "5V 设备诊断按次读取电压、报警码和八路反馈。"
        "输入电压按原始值除以 100 估算，输出电压按毫伏换算。"
        "通道反馈显示原始值，报警码含义待确认。\n\n"
        "24V 状态监测页每秒只读 P17。离开页面后停止监测。"
        "母线电压按 P17 ÷ 120 估算，尚未校准，未设置电压报警阈值。"
        "读数波动只记录变化，匹配报警码时暂停换算。"
        "实板需按厂家定义配置完整报警码，断开后清除。"
        "模拟码仅供演示，软件无法切断电源。\n\n"
        "开关不改变亮度。确认全部通道后可点击保存参数。"
        "如遇未确认状态，请查看通信日志并重新读取全部。\n\n"
        "点击模拟模式可在 CH3 下一次写入时模拟超时或 CRC 错误。");
}
