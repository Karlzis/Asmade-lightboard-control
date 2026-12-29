/**
 * @file src/diagnosticview.cpp
 * @brief 功能：展示 5V 单板电压、报警码和八路反馈。
 * @author Codex
 * @date 2026-12-28
 * CopyRight (C) Asmade
 */

#include "diagnosticview.h"
#include "lightboardprotocol.h"

#include <QGridLayout>
#include <QLabel>

using namespace LightboardProtocol;

namespace{

QString hexText(const int32_t &value, const int32_t &digits)
{
    return QString("%1").arg(value, digits, 16, QChar('0')).toUpper();
}

}

DiagnosticView::DiagnosticView(QWidget *parent) : QWidget(parent)
{
    auto *layout = new QVBoxLayout(this);
    auto *top    = new QHBoxLayout;
    auto *title  = new QHBoxLayout;
    auto *grid   = new QGridLayout;
    auto *lblTitle = new QLabel("通道反馈");
    auto *lblHint  = new QLabel("原始值  ·  单位待确认");

    layout->setContentsMargins(16, 16, 16, 16);
    layout->setSpacing(14);
    top->setSpacing(12);
    top->addWidget(createCard(BUS_VOLTAGE, "输入电压  Vbus"), 1);
    top->addWidget(createCard(OUTPUT_VOLTAGE, "输出电压  Vout"), 1);
    top->addWidget(createCard(ALARM_ADDRESS, "报警码"), 1);
    layout->addLayout(top, 4);
    lblTitle->setObjectName("title");
    lblHint->setObjectName("muted");
    title->addWidget(lblTitle);
    title->addSpacing(8);
    title->addWidget(lblHint);
    title->addStretch();
    layout->addLayout(title);
    grid->setSpacing(12);

    constexpr int32_t columns = 4;

    for(int32_t i = 0; i < CHANNEL_COUNT; ++i){
        const auto name = QString("CH%1").arg(i + 1);
        auto *wig = createCard(FIRST_FEEDBACK + i, name);

        grid->addWidget(wig, i / columns, i % columns);
    }
    layout->addLayout(grid, 6);
    clear();
}

QWidget *DiagnosticView::createCard(const int32_t &address,
                                    const QString &title)
{
    const auto id = "P" + hexText(address, 2);
    const bool isChannel = isFeedback(address);
    auto *frm = new QFrame;
    auto *layout = new QVBoxLayout(frm);
    auto *header = new QHBoxLayout;
    auto *numbers = new QHBoxLayout;
    auto *lblName = new QLabel(title);
    auto *lblId = new QLabel(id);
    auto *lblValue = new QLabel;
    auto *lblDetail = new QLabel;

    frm->setObjectName("card");
    layout->setContentsMargins(16, 12, 16, 12);
    layout->setSpacing(4);
    lblName->setStyleSheet("font-weight:600");
    lblId->setStyleSheet("font:14px Consolas; color:#637791");
    header->addWidget(lblName);
    header->addStretch();
    header->addWidget(lblId);
    layout->addLayout(header);
    layout->addStretch();
    lblValue->setObjectName("lblValue" + id);
    lblValue->setStyleSheet(isChannel ? "font:600 24px 'Segoe UI'"
                                      : "font:600 29px 'Segoe UI'");
    lblDetail->setObjectName("lblDetail" + id);
    numbers->addWidget(lblValue);
    numbers->addStretch();
    layout->addLayout(numbers);
    if(isChannel){
        numbers->addWidget(lblDetail);
    }else{
        layout->addWidget(lblDetail);
    }
    m_readings.insert(address, {lblValue, lblDetail});
    return frm;
}

int32_t DiagnosticView::count() const
{
    return m_readings.size();
}

void DiagnosticView::clear()
{
    for(const auto &item : qAsConst(m_readings)){
        item.lblValue->setText("—");
        item.lblDetail->clear();
    }
}

/*
 * 输入电压按样机实测比例估算，输出电压按参数表的毫伏单位换算。
 * @address：诊断寄存器地址。
 * @value：本轮原始读数，负数代表读取失败。
 * 无返回值。
 */
void DiagnosticView::onReading(int address, int value)
{
    if(!m_readings.contains(address)){
        return;
    }

    const auto item = m_readings.value(address);
    const bool isInvalid = address==ALARM_ADDRESS && value>MAX_ALARM_CODE;
    QString text;
    QString detail;

    if(value < 0){
        text = "—";
        detail = "读取失败";
    }else if(address == ALARM_ADDRESS){
        text = "0x" + hexText(value, 2);
        detail = isInvalid ? QString("超出协议范围 0～15")
                           : QString("十进制 %1  ·  含义待确认").arg(value);
    }else if(isFeedback(address)){
        text = QString::number(value);
        detail = "0x" + hexText(value, 2);
    }else if(address == BUS_VOLTAGE){
        constexpr double voltsPerCount = 0.01;

        text = QString("%1 V").arg(value * voltsPerCount, 0, 'f', 2);
        detail = QString("原始值 %1  ·  0x%2").arg(value).arg(hexText(value, 4));
    }else{
        constexpr double voltsPerMv = 0.001;

        text = QString("%1 V").arg(value * voltsPerMv, 0, 'f', 3);
        detail = QString("%1 mV").arg(value);
    }
    item.lblValue->setText(text);
    item.lblDetail->setText(detail);
    item.lblDetail->setStyleSheet(value<0 || isInvalid
        ? "color:#b04423; font-size:13px" : "color:#607489; font-size:13px");
}
