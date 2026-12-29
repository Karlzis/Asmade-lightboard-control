/**
 * @file src/statusmonitor.cpp
 * @brief 功能：按 24V 板状态字展示报警和变化记录，隔离实板与演示码。
 * @author Codex
 * @date 2026-12-29
 * CopyRight (C) Asmade
 */

#include "statusmonitor.h"
#include "lightboardprotocol.h"

#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QSpinBox>
#include <QTableWidget>
#include <QTime>
#include <QVBoxLayout>
#include <algorithm>

namespace{

QString wordText(const int32_t &value)
{
    if(value < 0){
        return "—";
    }
    return "0x" + QString("%1").arg(value, 3, 16, QChar('0')).toUpper();
}

QString alarmName(const int32_t &index)
{
    const QStringList names = {"母线欠压", "母线过压", "过电流"};

    return names.at(index);
}

QLabel *heading(const QString &text)
{
    auto *lbl = new QLabel(text);

    lbl->setObjectName("title");
    return lbl;
}

}

StatusMonitor::StatusMonitor(QWidget *parent) : QWidget(parent)
{
    auto *box = new QVBoxLayout(this);

    box->setContentsMargins(16, 14, 16, 14);
    box->setSpacing(12);
    createControls();
    createSummary();
    createHistory();
    m_timer.setInterval(PERIOD_MS);
    connect(&m_timer, &QTimer::timeout, this, &StatusMonitor::sigRead);
    reset(true, false);
}

QWidget *StatusMonitor::controls() const
{
    return m_frmControls;
}

void StatusMonitor::createControls()
{
    m_frmControls = new QFrame(this);

    auto *box = new QVBoxLayout(m_frmControls);
    auto *lblHint = new QLabel("离开此页即停止监测。\n"
                              "报警仅作提示，无法切断电源。");

    m_frmControls->setObjectName("card");
    box->setContentsMargins(16, 12, 16, 12);
    box->addWidget(heading("状态监测  ·  P17"));
    box->addStretch();
    m_cbScenario = new QComboBox;
    m_cbScenario->setObjectName("cbStatusScenario");
    m_cbScenario->addItem("模拟  ·  无报警", 0);
    for(int32_t i = 0; i < ALARM_COUNT; ++i){
        m_cbScenario->addItem("模拟  ·  " + alarmName(i), 1 << i);
    }
    m_cbScenario->addItem("模拟  ·  未知状态", 0xA55);
    box->addWidget(m_cbScenario);
    m_pbConfigure = new QPushButton("配置报警码");
    m_pbConfigure->setObjectName("pbStatusCodes");
    box->addWidget(m_pbConfigure);
    m_pbPause = new QPushButton;
    m_pbPause->setObjectName("pbStatusPause");
    box->addWidget(m_pbPause);
    box->addStretch();
    lblHint->setObjectName("muted");
    box->addWidget(lblHint);
    connect(m_pbConfigure, &QPushButton::clicked,
            this, &StatusMonitor::onConfigure);
    connect(m_pbPause, &QPushButton::clicked, this, [this](){
        setMonitoring(!m_timer.isActive());
    });
    connect(m_cbScenario, qOverload<int>(&QComboBox::activated),
            this, [this](){
        if(m_isSimulated && m_isConnected){
            const auto code = m_cbScenario->currentData().toUInt();

            emit sigSimulation(static_cast<uint16_t>(code));
            emit sigRead();
        }
    });
}

void StatusMonitor::createSummary()
{
    m_frmBanner = new QFrame;

    auto *row = new QHBoxLayout(m_frmBanner);
    auto *labels = new QVBoxLayout;
    auto *values = new QVBoxLayout;
    auto *bits = new QHBoxLayout;

    m_frmBanner->setObjectName("frmStatusBanner");
    row->setContentsMargins(20, 14, 20, 14);
    m_lblEvent = new QLabel;
    m_lblEvent->setObjectName("lblStatusEvent");
    m_lblDetail = new QLabel;
    m_lblDetail->setObjectName("lblStatusDetail");
    m_lblWord = new QLabel;
    m_lblWord->setObjectName("lblValueP17");
    m_lblWord->setStyleSheet("font:600 22px 'Consolas'");
    m_lblTime = new QLabel;
    m_lblTime->setObjectName("lblStatusTime");
    labels->addWidget(m_lblEvent);
    labels->addWidget(m_lblDetail);
    values->addWidget(m_lblWord, 0, Qt::AlignRight);
    values->addWidget(m_lblTime, 0, Qt::AlignRight);
    row->addLayout(labels);
    row->addStretch();
    row->addLayout(values);
    layout()->addWidget(m_frmBanner);
    layout()->addWidget(heading("状态位  ·  高位在左"));
    for(int32_t i = BIT_COUNT - 1; i >= 0; --i){
        auto *column = new QVBoxLayout;
        auto *lblBit = new QLabel(QString("Bit %1").arg(i));

        lblBit->setObjectName("muted");
        column->addWidget(lblBit, 0, Qt::AlignCenter);
        m_bits[i] = new QLabel;
        m_bits[i]->setAlignment(Qt::AlignCenter);
        column->addWidget(m_bits[i]);
        bits->addLayout(column, 1);
    }
    static_cast<QVBoxLayout *>(layout())->addLayout(bits);
}

void StatusMonitor::createHistory()
{
    auto *row = new QHBoxLayout;
    auto *lblHint = new QLabel("仅记录变化  ·  最近 50 条");

    row->addWidget(heading("状态记录"));
    row->addStretch();
    lblHint->setObjectName("muted");
    row->addWidget(lblHint);
    static_cast<QVBoxLayout *>(layout())->addLayout(row);
    m_twHistory = new QTableWidget(0, 4);
    m_twHistory->setObjectName("twStatusHistory");
    m_twHistory->setHorizontalHeaderLabels(
        {"时间", "状态", "P17 原始值", "较上次有效读数变化的位"});
    m_twHistory->setShowGrid(false);
    m_twHistory->verticalHeader()->hide();
    m_twHistory->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_twHistory->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_twHistory->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_twHistory->setFocusPolicy(Qt::NoFocus);
    m_twHistory->setStyleSheet(
        "QTableWidget{border:1px solid #dfe5eb; background:white;}"
        "QHeaderView::section{border:none; padding:6px;"
        "background:#f2f6fa; color:#536378;}");
    layout()->addWidget(m_twHistory);
}

/*
 * 新连接不继承旧板的基准值或报警码。示例码只来自模拟选项。
 * @isSimulated：是否使用模拟板。
 * @isConnected：当前是否已连接。
 * 无返回值。
 */
void StatusMonitor::reset(const bool &isSimulated, const bool &isConnected)
{
    m_timer.stop();
    m_isSimulated = isSimulated;
    m_isConnected = isConnected;
    m_reference = UNSET;
    m_last = NO_SAMPLE;
    m_previous = UNSET;
    m_codes.fill(UNSET);
    if(isSimulated){
        for(int32_t i = 0; i < ALARM_COUNT; ++i){
            m_codes[i] = m_cbScenario->itemData(i + 1).toInt();
        }
    }
    m_twHistory->setRowCount(0);
    m_cbScenario->setCurrentIndex(0);
    m_cbScenario->setVisible(isSimulated);
    m_pbConfigure->setVisible(!isSimulated);
    m_frmControls->setEnabled(isConnected);
    m_pbPause->setText("开始监测");
    render(UNSET, isConnected ? "等待读取" : "未连接", false);
    m_lblTime->setText("--:--:--");
}

void StatusMonitor::setMonitoring(const bool &isActive)
{
    if(isActive && m_isConnected){
        m_timer.start();
        m_pbPause->setText("暂停监测");
        emit sigRead();
    }else{
        m_timer.stop();
        m_pbPause->setText("继续监测");
    }
    emit sigActivity(m_timer.isActive());
}

/*
 * 仅按用户确认的完整状态字匹配，不把位号或零值当作固件定义。
 * @value：校验后的状态字或读取失败标识。
 * 返回当前事件名称。
 */
QString StatusMonitor::describe(const int32_t &value) const
{
    if(value < 0){
        return "读取失败";
    }
    for(int32_t i = 0; i < ALARM_COUNT; ++i){
        if(m_codes[i] == value){
            return alarmName(i) + "报警";
        }
    }
    if(m_isSimulated && value==0){
        return "无报警";
    }
    return value == m_reference ? "状态码待确认" : "状态变化";
}

void StatusMonitor::onReading(const int32_t &value)
{
    if(!m_isConnected){
        return;
    }

    const auto time = QTime::currentTime().toString("HH:mm:ss");
    const bool hasFirst = (m_reference >= 0);

    if(!hasFirst && value>=0){
        m_reference = value;
    }

    const auto event = describe(value);
    const bool isAlert = value<0 || value!=m_reference
        || std::find(m_codes.begin(), m_codes.end(), value)!=m_codes.end();
    const bool hasWarning = isAlert && !(m_isSimulated && value==0);

    m_lblTime->setText("最近读取  " + time);
    if(m_last == value){
        return;
    }
    render(value, event, hasWarning);
    addEvent(time, event, value, hasWarning);
    m_last = value;
    if(value >= 0){
        m_previous = value;
    }
}

void StatusMonitor::render(const int32_t &value, const QString &event,
                           const bool &isAlert)
{
    const auto prefix = m_isSimulated ? "模拟  ·  " : "";
    const auto text = value < 0 ? QString("—")
                    : QString("%1  /  %2").arg(wordText(value)).arg(value);
    const auto configured = std::count_if(m_codes.begin(), m_codes.end(),
                                          [](int code){ return code >= 0; });
    QString hint = "尚未设置报警码，仅提示状态变化。";

    if(m_isSimulated){
        hint = "演示码仅用于模拟，不代表实板定义。";
    }else if(configured > 0){
        hint = QString("本次连接配置了 %1 个完整码，未匹配时状态未知。")
               .arg(configured);
    }

    m_lblWord->setText("P17   " + text);
    m_lblEvent->setText(prefix + event);
    m_lblDetail->setText(value<0 && isAlert
        ? "当前状态未知，请检查通信日志。" : hint);
    m_frmBanner->setStyleSheet(isAlert
        ? "QFrame#frmStatusBanner{background:#fff1ee; border-radius:9px;"
          "border:1px solid #efb3a9;} QLabel{color:#a33222;}"
        : "QFrame#frmStatusBanner{background:#f1f6fc; border-radius:9px;"
          "border:1px solid #d0dfee;} QLabel{color:#25476c;}");
    m_lblEvent->setStyleSheet("font-size:22px; font-weight:600");
    m_lblDetail->setStyleSheet("font-size:13px");
    for(int32_t i = 0; i < BIT_COUNT; ++i){
        const bool isSet = value>=0 && (value & (1 << i));

        m_bits[i]->setText(value < 0 ? "—" : (isSet ? "1" : "0"));
        m_bits[i]->setStyleSheet(isSet
            ? "background:#ffe4cf; color:#a4440c; padding:7px;"
              "border-radius:5px; font:bold 16px Consolas"
            : "background:#f1f4f8; color:#536378; padding:7px;"
              "border-radius:5px; font:16px Consolas");
    }
}

/*
 * 保留最近的状态变化，通信恢复后与上一次有效读数对比。
 * @time：本次读取时间。
 * @event：事件名称。
 * @value：状态字，负数表示无法读取。
 * @isAlert：是否强调显示。
 * 无返回值。
 */
void StatusMonitor::addEvent(const QString &time, const QString &event,
                             const int32_t &value, const bool &isAlert)
{
    QStringList bits;

    if(m_previous>=0 && value>=0){
        const auto changes = m_previous ^ value;

        for(int32_t i = BIT_COUNT - 1; i >= 0; --i){
            if(changes & (1 << i)){
                bits << QString::number(i);
            }
        }
    }
    if(m_twHistory->rowCount() >= HISTORY_SIZE){
        m_twHistory->removeRow(HISTORY_SIZE - 1);
    }
    m_twHistory->insertRow(0);

    const QStringList fields = {time, event, wordText(value),
        bits.isEmpty() ? "—" : bits.join(", ")};

    for(int32_t i = 0; i < fields.size(); ++i){
        auto *item = new QTableWidgetItem(fields[i]);

        item->setTextAlignment(Qt::AlignCenter);
        item->setToolTip(fields[i]);
        if(isAlert){
            item->setForeground(QColor("#a33222"));
        }
        m_twHistory->setItem(0, i, item);
    }
    m_twHistory->scrollToTop();
    emit sigEvent(m_lblEvent->text() + "  ·  P17 " + wordText(value), isAlert);
}

/*
 * 配置只对本次实板连接生效，不向板卡写入任何参数。
 * 无返回值。
 */
void StatusMonitor::onConfigure()
{
    if(m_isSimulated || !m_isConnected){
        return;
    }

    QDialog dialog(this);
    auto *form = new QFormLayout(&dialog);
    auto *buttons = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    auto *lblError = new QLabel;
    std::array<QSpinBox *, ALARM_COUNT> fields = {};

    dialog.setWindowTitle("P17 报警码设置");
    form->addRow(new QLabel("只填写厂家确认的完整状态码（十进制）。\n"
                            "仅本次连接有效，未知项请保留未设置。"));
    for(int32_t i = 0; i < ALARM_COUNT; ++i){
        auto *sbCode = new QSpinBox;

        sbCode->setObjectName(QString("sbAlarm%1").arg(i));
        sbCode->setRange(UNSET, LightboardProtocol::MAX_BOARD_STATUS);
        sbCode->setSpecialValueText("未设置");
        sbCode->setValue(m_codes[i]);
        form->addRow(alarmName(i), sbCode);
        fields[i] = sbCode;
    }
    lblError->setStyleSheet("color:#b04423");
    form->addRow(lblError);
    buttons->button(QDialogButtonBox::Ok)->setText("应用");
    buttons->button(QDialogButtonBox::Cancel)->setText("取消");
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, [&](){
        Codes codes = {};

        for(int32_t i = 0; i < ALARM_COUNT; ++i){
            const auto code = fields[i]->value();
            const auto end = codes.begin() + i;

            if(code>=0 && std::find(codes.begin(), end, code)!=end){
                lblError->setText("不同报警不能使用相同的完整码。");
                return;
            }
            codes[i] = code;
        }
        dialog.accept();
    });
    if(dialog.exec()!=QDialog::Accepted || !m_isConnected || m_isSimulated){
        return;
    }
    for(int32_t i = 0; i < ALARM_COUNT; ++i){
        m_codes[i] = fields[i]->value();
    }
    m_last = NO_SAMPLE;
    emit sigEvent("本次连接的 P17 报警码设置已更新", false);
    emit sigRead();
}
