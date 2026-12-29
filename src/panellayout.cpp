/**
 * @file src/panellayout.cpp
 * @brief 功能：组织控制台各区域与八路亮度控件。
 * @author Codex
 * @date 2026-12-24
 * CopyRight (C) Asmade
 */

#include "controlpanel.h"
#include "diagnosticview.h"
#include "simulatedboard.h"
#include "statusmonitor.h"

#include <QButtonGroup>
#include <QComboBox>
#include <QLabel>
#include <QMenu>
#include <QPainter>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QTextEdit>
#include <QVBoxLayout>

using namespace LightboardProtocol;

namespace{

QLabel *label(const QString &text, const QString &name = "muted")
{
    auto *lbl = new QLabel(text);

    lbl->setObjectName(name);
    return lbl;
}

QPushButton *button(const QString &text, const QString &name = {})
{
    auto *pb = new QPushButton(text);

    pb->setObjectName(name);
    pb->setCursor(Qt::PointingHandCursor);
    return pb;
}

QFrame *card()
{
    auto *frm = new QFrame;

    frm->setObjectName("card");
    return frm;
}

QFrame *rule(const bool &isVertical = false)
{
    auto *frm = new QFrame;

    frm->setObjectName("rule");
    if(isVertical){
        frm->setFixedWidth(1);
    }else{
        frm->setFixedHeight(1);
    }
    return frm;
}

enum Icon_e{
    PLUG,
    BOLT,
    THERMOMETER,
    TERMINAL
};

QWidget *heading(const Icon_e &icon, const QString &title)
{
    auto *wig     = new QWidget;
    auto *layout  = new QHBoxLayout(wig);
    auto *lblIcon = new QLabel;
    QPixmap image(40, 40);

    image.setDevicePixelRatio(2);
    image.fill(Qt::transparent);

    QPainter painter(&image);

    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(QColor("#d67537"), 1.5, Qt::SolidLine,
                        Qt::RoundCap, Qt::RoundJoin));
    if(icon == PLUG){
        painter.drawLine(6, 2, 6, 6);
        painter.drawLine(14, 2, 14, 6);
        painter.drawLine(2, 6, 18, 6);
        painter.drawLine(4, 6, 4, 10);
        painter.drawLine(16, 6, 16, 10);
        painter.drawArc(4, 5, 12, 10, 0, -180 * 16);
        painter.drawLine(10, 15, 10, 19);
    }else if(icon == BOLT){
        painter.drawPolygon(QPolygon({{12, 1}, {3, 11}, {9, 11},
                                      {8, 19}, {17, 8}, {11, 8}}));
    }else if(icon == THERMOMETER){
        painter.drawRoundedRect(6, 1, 6, 14, 3, 3);
        painter.setBrush(Qt::white);
        painter.drawEllipse(QPoint(9, 14), 4, 4);
        painter.drawLine(9, 7, 9, 15);
        painter.drawLine(15, 4, 18, 4);
        painter.drawLine(15, 8, 17, 8);
    }else{
        painter.drawRoundedRect(1, 3, 18, 14, 3, 3);
        painter.drawLine(5, 7, 8, 10);
        painter.drawLine(8, 10, 5, 13);
        painter.drawLine(11, 13, 15, 13);
    }
    painter.end();
    lblIcon->setPixmap(image);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);
    layout->addWidget(lblIcon);
    layout->addWidget(label(title, "title"));
    return wig;
}

}

QWidget *ControlPanel::createHeader()
{
    auto *wig      = new QWidget;
    auto *layout   = new QHBoxLayout(wig);
    auto *pbHelp   = button("ⓘ  使用说明", "plain");
    auto *pbMode   = button("模拟模式", "mode");
    auto *menu     = new QMenu(pbMode);
    auto *actMode  = menu->addAction("切换到实板串口");

    actMode->setObjectName("actMode");
    menu->addSeparator();

    auto *actCrc   = menu->addAction("下一次 CH3 写入模拟 CRC 错误");
    auto *actDelay = menu->addAction("下一次 CH3 写入模拟超时");

    wig->setObjectName("header");
    wig->setFixedHeight(60);
    layout->setContentsMargins(28, 10, 28, 10);
    layout->setSpacing(18);
    layout->addWidget(label(
        "<span style='font:italic 900 23px Arial;color:#d67537'>"
        "ASMADE</span>  <b style='font-size:19px'>卓兴</b>", "brand"));
    layout->addWidget(rule(true));
    layout->addWidget(label("灯光控制台", "title"));
    layout->addStretch();
    layout->addWidget(pbMode);
    layout->addWidget(pbHelp);
    pbMode->setMenu(menu);
    connect(pbHelp, &QPushButton::clicked, this, [this](){
        showHelp();
    });
    connect(menu, &QMenu::aboutToShow, this, [this, actCrc, actDelay](){
        actCrc->setEnabled(m_board != nullptr);
        actDelay->setEnabled(m_board != nullptr);
    });
    connect(actMode, &QAction::triggered, this, [this, pbMode, actMode](){
        closeDevice();
        m_isSimulated = !m_isSimulated;
        pbMode->setText(m_isSimulated ? "模拟模式" : "实板串口");
        actMode->setText(m_isSimulated ? "切换到实板串口" : "切换到模拟模式");
        m_cbPort->clear();
        scanPorts();
        if(m_isSimulated){
            openDevice();
        }
    });
    connect(menu, &QMenu::triggered, this,
            [this, actCrc, actDelay](QAction *action){
        if(m_board && (action==actCrc || action==actDelay)){
            m_board->setFault(action == actCrc ? SimulatedBoard::BAD_CRC
                                               : SimulatedBoard::TIMEOUT);
            onTrace("系统", action->text());
        }
    });
    return wig;
}

QWidget *ControlPanel::createDevice()
{
    auto *frm      = card();
    auto *layout   = new QVBoxLayout(frm);
    auto *title    = new QHBoxLayout;
    auto *model    = new QHBoxLayout;
    auto *port     = new QHBoxLayout;
    auto *speed    = new QHBoxLayout;
    auto *group    = new QButtonGroup(this);

    layout->setContentsMargins(16, 14, 16, 14);
    layout->setSpacing(7);
    m_lblConnection = label("");
    title->addWidget(heading(PLUG, "设备连接"));
    title->addStretch();
    title->addWidget(m_lblConnection);
    layout->addLayout(title);
    layout->addStretch();
    layout->addWidget(label("控制板型号"));
    m_pbFive = button("5V", "pbFive");
    m_pbFull = button("24V", "pbFull");
    for(auto *pb : {m_pbFive, m_pbFull}){
        pb->setCheckable(true);
        group->addButton(pb);
        model->addWidget(pb);
    }
    m_pbFull->setChecked(true);
    layout->addLayout(model);
    layout->addWidget(label("串口"));
    m_cbPort = new QComboBox;
    m_cbPort->setObjectName("cbPort");
    m_pbScan = button("⟳", "pbScan");
    m_pbScan->setToolTip("重新扫描串口");
    m_pbScan->setStyleSheet("font:18px 'Segoe UI Symbol'");
    port->addWidget(m_cbPort, 1);
    port->addWidget(m_pbScan);
    layout->addLayout(port);
    speed->addWidget(label("波特率"));
    speed->addStretch();
    speed->addWidget(label("115200 bps"));
    layout->addLayout(speed);
    layout->addStretch();
    m_pbConnect = button("连接设备", "pbConnect");
    layout->addWidget(m_pbConnect);
    return frm;
}

QWidget *ControlPanel::createActions()
{
    auto *frm      = card();
    auto *layout   = new QVBoxLayout(frm);
    auto *power    = new QHBoxLayout;
    auto *level    = new QHBoxLayout;
    auto *sbMaster = new QSpinBox;
    auto *sldAll   = new QSlider(Qt::Horizontal);
    auto *pbApply  = button("应用到全部通道", "apply");

    layout->setContentsMargins(16, 14, 16, 14);
    layout->setSpacing(8);
    layout->addWidget(heading(BOLT, "快捷操作"), 0, Qt::AlignLeft);
    layout->addStretch();
    m_pbOn  = button("全部开启", "pbOn");
    m_pbOff = button("全部关闭", "pbOff");
    power->addWidget(m_pbOn);
    power->addWidget(m_pbOff);
    layout->addLayout(power);
    sbMaster->setObjectName("sbMaster");
    sbMaster->setRange(0, MAX_BRIGHTNESS);
    sbMaster->setValue(128);
    sbMaster->setButtonSymbols(QSpinBox::NoButtons);
    sbMaster->setAlignment(Qt::AlignCenter);
    sbMaster->setFixedWidth(56);
    level->addWidget(label("统一亮度"));
    level->addStretch();
    level->addWidget(sbMaster);
    layout->addLayout(level);
    sldAll->setRange(0, MAX_BRIGHTNESS);
    sldAll->setValue(sbMaster->value());
    sldAll->setMinimumHeight(20);
    layout->addWidget(sldAll);
    layout->addStretch();
    layout->addWidget(pbApply);
    connect(sldAll, &QSlider::valueChanged, sbMaster, &QSpinBox::setValue);
    connect(sbMaster, qOverload<int>(&QSpinBox::valueChanged),
            sldAll, &QSlider::setValue);
    connect(pbApply, &QPushButton::clicked, this, [this, sbMaster](){
        m_session.setAll(sbMaster->value());
    });
    connect(m_pbOn, &QPushButton::clicked, this, [this](){
        m_session.setSwitches(0xFF, true);
    });
    connect(m_pbOff, &QPushButton::clicked, this, [this](){
        m_session.setSwitches(0xFF, false);
    });
    return frm;
}

QWidget *ControlPanel::createSampling()
{
    auto *frm    = card();
    auto *layout = new QVBoxLayout(frm);
    auto *title  = new QHBoxLayout;
    auto *period = new QHBoxLayout;
    auto *last   = new QHBoxLayout;

    layout->setContentsMargins(16, 14, 16, 14);
    title->addWidget(heading(THERMOMETER, "温度采集"));
    title->addStretch();
    m_lblSampling = label("未连接");
    title->addWidget(m_lblSampling);
    layout->addLayout(title);
    layout->addStretch();
    m_cbPeriod = new QComboBox;
    m_cbPeriod->setObjectName("cbPeriod");
    for(int32_t seconds : {1, 2, 5}){
        m_cbPeriod->addItem(QString("%1 秒").arg(seconds), seconds * 1000);
    }
    period->addWidget(label("采样间隔"));
    period->addStretch();
    m_cbPeriod->setMinimumWidth(105);
    period->addWidget(m_cbPeriod);
    layout->addLayout(period);
    layout->addStretch();
    m_lblLast = label("--:--:--");
    last->addWidget(label("上次采集"));
    last->addStretch();
    last->addWidget(m_lblLast);
    layout->addLayout(last);
    layout->addStretch();
    m_pbPause = button("暂停采集", "pbPause");
    layout->addWidget(m_pbPause);
    m_poll.setInterval(m_cbPeriod->currentData().toInt());
    connect(&m_poll, &QTimer::timeout, this, &ControlPanel::onSample);
    connect(m_cbPeriod, qOverload<int>(&QComboBox::currentIndexChanged),
            this, [this](){
        m_poll.setInterval(m_cbPeriod->currentData().toInt());
    });
    connect(m_pbPause, &QPushButton::clicked, this, [this](){
        if(m_isPaused){
            startSampling();
            return;
        }
        m_isPaused = true;
        m_poll.stop();
        m_session.cancelTemperatures();
        m_isSampling = false;
        m_wigTemperature->breakTrend();
        m_lblSampling->setText("已暂停");
        m_lblSampling->setStyleSheet("color:#607489");
        m_pbPause->setText("继续采集");
        onTrace("系统", "已暂停温度采集");
    });
    return frm;
}

QWidget *ControlPanel::createDiagnosticInfo()
{
    auto *frm     = card();
    auto *layout  = new QVBoxLayout(frm);
    auto *time    = new QHBoxLayout;
    auto *count   = new QHBoxLayout;
    auto *lblHint = label("输入电压按原始值 ÷ 100 估算。\n"
                          "输出电压按毫伏换算。");

    layout->setContentsMargins(16, 14, 16, 14);
    layout->addWidget(heading(BOLT, "单次诊断"), 0, Qt::AlignLeft);
    layout->addStretch();
    m_lblDiagTime = label("--:--:--", "lblDiagTime");
    time->addWidget(label("上次读取"));
    time->addStretch();
    time->addWidget(m_lblDiagTime);
    layout->addLayout(time);
    layout->addStretch();
    m_lblDiagCount = label("未读取", "lblDiagCount");
    count->addWidget(label("成功读取"));
    count->addStretch();
    count->addWidget(m_lblDiagCount);
    layout->addLayout(count);
    layout->addStretch();
    layout->addWidget(rule());
    layout->addWidget(lblHint);
    return frm;
}

QWidget *ControlPanel::createChannels()
{
    auto *frm    = card();
    auto *layout = new QVBoxLayout(frm);
    auto *title  = new QHBoxLayout;
    auto *row    = new QHBoxLayout;

    layout->setContentsMargins(1, 1, 1, 1);
    layout->setSpacing(0);
    title->setContentsMargins(16, 9, 16, 9);
    m_pbLighting = button("通道调光", "pbLighting");
    m_pbMonitoring = button("温度监控", "pbMonitoring");
    m_pbDiagnostics = button("设备诊断", "pbDiagnostics");
    m_pbStatus = button("状态监测", "pbStatus");
    for(auto *pb : {m_pbLighting, m_pbMonitoring, m_pbDiagnostics,
                    m_pbStatus}){
        pb->setCheckable(true);
        pb->setFixedWidth(108);
        title->addWidget(pb);
    }
    connect(m_pbLighting, &QPushButton::clicked, this, [this](){
        showView(LIGHTING);
    });
    connect(m_pbMonitoring, &QPushButton::clicked, this, [this](){
        showView(TEMPERATURE);
    });
    connect(m_pbDiagnostics, &QPushButton::clicked, this, [this](){
        showView(DIAGNOSTICS);
    });
    connect(m_pbStatus, &QPushButton::clicked, this, [this](){
        showView(STATUS);
    });
    m_lblStatus = label("");
    m_lblStatus->setAlignment(Qt::AlignCenter);
    m_lblStatus->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    title->addWidget(m_lblStatus, 1);
    m_pbRead = button("↻  读取全部", "pbRead");
    m_pbSave = button("保存参数", "primary");
    m_pbRead->setFixedWidth(108);
    m_pbSave->setFixedWidth(108);
    title->addWidget(m_pbRead);
    title->addSpacing(10);
    title->addWidget(m_pbSave);
    m_pbSample = button("↻  立即读取", "pbSample");
    m_pbSample->setFixedWidth(108);
    title->addWidget(m_pbSample);
    connect(m_pbSample, &QPushButton::clicked, this, &ControlPanel::onSample);
    m_pbDiagnose = button("↻  读取诊断", "pbDiagnose");
    m_pbDiagnose->setFixedWidth(108);
    title->addWidget(m_pbDiagnose);
    connect(m_pbDiagnose, &QPushButton::clicked,
            this, &ControlPanel::onReadDiagnostics);
    m_pbStatusRead = button("↻  立即读取", "pbStatusRead");
    m_pbStatusRead->setFixedWidth(108);
    title->addWidget(m_pbStatusRead);
    connect(m_pbStatusRead, &QPushButton::clicked,
            &m_session, &BoardSession::readBoardStatus);
    layout->addLayout(title);
    layout->addWidget(rule());
    m_wigChannels = new QWidget;
    row->setContentsMargins(6, 14, 6, 12);
    row->setSpacing(0);
    for(int32_t i = 0; i < CHANNEL_COUNT; ++i){
        auto *wig = new ChannelStrip(i + FIRST_CHANNEL, m_wigChannels);

        if(i != 0){
            row->addWidget(rule(true));
        }
        m_channels[i] = wig;
        row->addWidget(wig, 1);
        connect(wig, &ChannelStrip::sigLevel, this, [this, i](int value){
            m_session.setLevel(i + FIRST_CHANNEL, value);
        });
        connect(wig, &ChannelStrip::sigPower, this, [this, i](bool isOn){
            m_session.setSwitches(1 << i, isOn);
        });
    }
    m_wigChannels->setLayout(row);
    layout->addWidget(m_wigChannels, 1);
    m_wigTemperature = new TemperatureView(frm);
    layout->addWidget(m_wigTemperature, 1);
    m_wigDiagnostics = new DiagnosticView(frm);
    layout->addWidget(m_wigDiagnostics, 1);
    layout->addWidget(m_wigStatus, 1);
    return frm;
}

QWidget *ControlPanel::createLog()
{
    auto *frm     = card();
    auto *layout  = new QVBoxLayout(frm);
    auto *title   = new QHBoxLayout;
    auto *pbClear = button("清空", "plain");
    auto *pbFold  = button("收起  ⌃", "plain");
    auto *frmRule = rule();

    layout->setContentsMargins(16, 4, 16, 4);
    layout->setSpacing(3);
    title->addWidget(heading(TERMINAL, "通信日志"));
    title->addStretch();
    title->addWidget(pbClear);
    title->addWidget(rule(true));
    title->addWidget(pbFold);
    layout->addLayout(title);
    layout->addWidget(frmRule);
    m_teLog = new QTextEdit;
    m_teLog->setReadOnly(true);
    m_teLog->document()->setMaximumBlockCount(400);
    m_teLog->setMinimumHeight(60);
    m_teLog->setMaximumHeight(98);
    layout->addWidget(m_teLog);
    connect(pbClear, &QPushButton::clicked, m_teLog, &QTextEdit::clear);
    connect(pbFold, &QPushButton::clicked, this, [this, pbFold, frmRule](){
        const bool isHidden = m_teLog->isHidden();

        m_teLog->setVisible(isHidden);
        frmRule->setVisible(isHidden);
        pbFold->setText(isHidden ? "收起  ⌃" : "展开  ⌄");
    });
    return frm;
}
