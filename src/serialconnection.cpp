/**
 * @file src/serialconnection.cpp
 * @brief 功能：实现串口参数确认、异步收发和断线清理。
 * @author Codex
 * @date 2026-12-24
 * CopyRight (C) Asmade
 */

#include "controlpanel.h"

#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QPushButton>
#include <QSerialPort>
#include <QSpinBox>

namespace{

/*
 * 在打开真实串口前确认尚待板卡验证的参数。
 * @port：即将打开的端口。
 * @options：输入当前板卡设置，确认后返回新设置。
 * @hasTwoStops：是否使用两个停止位。
 * @parent：对话框所属窗口。
 * 返回用户是否选择连接。
 */
bool confirmPort(const QString &port, BoardOptions_t &options,
                 bool &hasTwoStops, QWidget *parent)
{
    QDialog dialog(parent);
    auto *layout   = new QFormLayout(&dialog);
    auto *cbStop   = new QComboBox;
    auto *cbActive = new QComboBox;
    auto *cbCrc    = new QComboBox;
    auto *sbSave   = new QSpinBox;
    auto *sbWait   = new QSpinBox;
    auto *buttons  = new QDialogButtonBox(QDialogButtonBox::Ok
                                          | QDialogButtonBox::Cancel);
    const auto model = options.isFiveVolt ? "5V" : "24V";

    dialog.setWindowTitle("实板串口设置");
    layout->setContentsMargins(20, 18, 20, 18);
    layout->setSpacing(12);
    layout->addRow(new QLabel(QString("%1 · %2 · 115200 bps · 8 位 · 无校验")
                              .arg(model).arg(port)));
    cbStop->addItems({"1", "2"});
    cbStop->setCurrentIndex(hasTwoStops ? 1 : 0);
    cbActive->addItems({"高电平有效（1 开）", "低电平有效（0 开）"});
    cbActive->setCurrentIndex(options.isActiveLow ? 1 : 0);
    cbCrc->addItems({"低字节在前", "高字节在前"});
    cbCrc->setCurrentIndex(options.isHighFirst ? 1 : 0);
    sbSave->setRange(0, 255);
    sbSave->setDisplayIntegerBase(16);
    sbSave->setPrefix("0x");
    sbSave->setValue(options.saveByte);
    sbWait->setRange(50, 5000);
    sbWait->setSuffix(" ms");
    sbWait->setValue(options.timeout);
    layout->addRow("停止位", cbStop);
    layout->addRow("开关电平", cbActive);
    layout->addRow("CRC 字节序", cbCrc);
    layout->addRow("保存指令数据", sbSave);
    layout->addRow("回复超时", sbWait);
    layout->addRow(new QLabel("请核对板卡参数。\n"
                              "连接后仅读取，点击保存才写入板载存储器。"));
    buttons->button(QDialogButtonBox::Ok)->setText("连接并读取");
    buttons->button(QDialogButtonBox::Cancel)->setText("取消");
    layout->addRow(buttons);
    QObject::connect(buttons, &QDialogButtonBox::accepted,
                     &dialog, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected,
                     &dialog, &QDialog::reject);
    if(dialog.exec() != QDialog::Accepted){
        return false;
    }
    hasTwoStops = (cbStop->currentIndex() == 1);
    options.isActiveLow = (cbActive->currentIndex() == 1);
    options.isHighFirst = (cbCrc->currentIndex() == 1);
    options.saveByte = static_cast<uint8_t>(sbSave->value());
    options.timeout = sbWait->value();
    return true;
}

}

/*
 * 成功打开后将串口生命周期与本次连接绑定。
 * @port：用户选择的串口名称。
 * 返回：0 表示成功，负数表示取消或打开失败。
 */
int32_t ControlPanel::openSerial(const QString &port)
{
    m_options.isFiveVolt = m_isFiveVolt;
    m_options.isSerial = true;
    if(!confirmPort(port, m_options, m_hasTwoStops, this)){
        return -1;
    }

    auto *serial = new QSerialPort(port, this);
    const auto stop = m_hasTwoStops ? QSerialPort::TwoStop
                                    : QSerialPort::OneStop;

    if(!serial->setBaudRate(QSerialPort::Baud115200)
        || !serial->setDataBits(QSerialPort::Data8)
        || !serial->setParity(QSerialPort::NoParity)
        || !serial->setStopBits(stop)
        || !serial->setFlowControl(QSerialPort::NoFlowControl)
        || !serial->open(QIODevice::ReadWrite)){
        const auto error = port + " 打开失败 · " + serial->errorString();

        delete serial;
        onTrace("错误", error);
        showStatus(error, true);
        return -2;
    }
    m_serial = serial;
    connect(serial, &QSerialPort::readyRead, serial, [this, serial](){
        m_session.onBytes(serial->readAll());
    });
    connect(&m_session, &BoardSession::sigSend, serial,
            [this, serial](const QByteArray &bytes){
        if(serial->write(bytes) != bytes.size()){
            serialFailure("发送失败 · " + serial->errorString());
        }
    });
    connect(serial, &QSerialPort::errorOccurred, serial,
            [this, serial](QSerialPort::SerialPortError code){
        if(code!=QSerialPort::NoError && serial==m_serial){
            serialFailure(serial->errorString());
        }
    }, Qt::QueuedConnection);
    onTrace("系统", QString("串口 8N%1 · %2有效 · 超时 %3 ms · CRC %4")
            .arg(m_hasTwoStops ? 2 : 1)
            .arg(m_options.isActiveLow ? "低电平" : "高电平")
            .arg(m_options.timeout)
            .arg(m_options.isHighFirst ? "高字节在前" : "低字节在前"));
    return 0;
}

void ControlPanel::closeSerial()
{
    if(!m_serial){
        return;
    }

    auto *serial = m_serial;

    m_serial = nullptr;
    disconnect(&m_session, nullptr, serial, nullptr);
    disconnect(serial, nullptr, serial, nullptr);
    serial->close();
    serial->deleteLater();
}

void ControlPanel::serialFailure(const QString &reason)
{
    const auto error = "串口已断开 · " + reason;

    closeDevice();
    showStatus(error, true);
    onTrace("错误", error);
}
