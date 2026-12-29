/**
 * @file src/simulatedboard.cpp
 * @brief 功能：模拟板卡的寄存器读写、保存和可复现的单路故障。
 * @author Codex
 * @date 2026-12-24
 * CopyRight (C) Asmade
 */

#include "simulatedboard.h"
#include "lightboardprotocol.h"

#include <QSettings>
#include <QTime>
#include <QTimer>
#include <cmath>
#include <cstring>

using namespace LightboardProtocol;

SimulatedBoard::SimulatedBoard(const bool &isFiveVolt, const QString &port,
                               QObject *parent)
    : QObject(parent), m_isFiveVolt(isFiveVolt)
{
    const QString board = isFiveVolt ? "5V" : "24V";
    const auto defaults = isFiveVolt ? "40689654cb78b45abf"
                                     : "b880d94c9e6600c4b7";
    QSettings settings;

    m_key = "devices/" + board + "/" + port;
    m_registers = settings.value(m_key).toByteArray();
    if(m_registers.size() != SWITCH_ADDRESS){
        m_registers = QByteArray::fromHex(defaults);
    }
}

void SimulatedBoard::setFault(const Fault_e &fault)
{
    m_fault = fault;
}

void SimulatedBoard::setBoardStatus(const uint16_t &status)
{
    if(!m_isFiveVolt && status<=MAX_BOARD_STATUS){
        m_boardStatus = status;
    }
}

int32_t SimulatedBoard::store()
{
    QSettings settings;

    settings.setValue(m_key, m_registers);
    settings.sync();
    return settings.status() == QSettings::NoError ? 0 : -1;
}

void SimulatedBoard::replyTemperature(const int32_t &address)
{
    if(!m_isFiveVolt){
        emit sigFailure("设备不支持温度读取");
        return;
    }

    constexpr int32_t bases[SENSOR_COUNT] = {348, 316, 287, 256};
    const auto index = address - FIRST_SENSOR;
    const double t = QTime::currentTime().msecsSinceStartOfDay() * 0.001;
    const double wave = 9 * std::sin(t / (5 + index) + 4 * index)
                        + 4 * std::cos(t * 0.38 + index);
    const auto raw = static_cast<uint16_t>(bases[index] + qRound(wave));
    SensorFrame frame = {};

    if(buildSensorReply(address, raw, frame) != OK){
        emit sigFailure("无效温度地址");
        return;
    }

    const auto data = reinterpret_cast<const char *>(frame.data());
    const QByteArray reply(data, SENSOR_FRAME_SIZE);

    QTimer::singleShot(0, this, [this, reply](){
        emit sigBytes(reply);
    });
}

/*
 * 24V 模拟板仅提供 P17 状态字。5V 反馈随亮度设定与开关变化。
 * @address：已通过协议检查的诊断地址。
 * 无返回值。
 */
void SimulatedBoard::replyDiagnostic(const int32_t &address)
{
    const bool isBoardStatus = (address == BOARD_STATUS);

    if(isBoardStatus == m_isFiveVolt){
        emit sigFailure("该板型不支持此诊断地址");
        return;
    }

    constexpr uint32_t busRaw = 2444;
    constexpr uint32_t outputMv = 5580;
    uint32_t value = 0;
    DiagnosticFrame frame = {};

    if(isBoardStatus){
        value = m_boardStatus;
    }else if(address == BUS_VOLTAGE){
        value = busRaw;
    }else if(address == OUTPUT_VOLTAGE){
        value = outputMv;
    }else if(isFeedback(address)){
        const int32_t i = address - FIRST_FEEDBACK;
        const auto bits = m_registers.at(SWITCH_ADDRESS - FIRST_CHANNEL);
        const bool isOn = i<CHANNEL_COUNT/2 || (bits & (1 << i));

        value = isOn ? static_cast<uint8_t>(m_registers.at(i)) : 0;
    }
    if(buildDiagnosticReply(address, value, frame) != OK){
        emit sigFailure("无效诊断读数");
        return;
    }

    const auto data = reinterpret_cast<const char *>(frame.data());
    const QByteArray reply(data, responseSize(address));

    QTimer::singleShot(0, this, [this, reply](){
        emit sigBytes(reply);
    });
}

/*
 * 仅在收到保存命令时写入本机。故障只影响下一次 CH3 写入回复。
 * @bytes：会话生成的请求帧。
 * 无返回值。
 */
void SimulatedBoard::onSend(const QByteArray &bytes)
{
    if(bytes.size() != FRAME_SIZE){
        emit sigFailure("请求长度错误");
        return;
    }

    const auto command = static_cast<Command_e>(bytes.at(0));
    const auto address = static_cast<uint8_t>(bytes.at(1));
    auto value         = static_cast<uint8_t>(bytes.at(2));
    Frame frame        = {};

    if(buildFrame(command, address, value, frame)!=OK
        || std::memcmp(frame.data(), bytes.constData(), FRAME_SIZE)!=0){
        emit sigBytes(QByteArray::fromHex("ff"));
        return;
    }
    if(isDiagnostic(address)){
        replyDiagnostic(address);
        return;
    }
    if(isSensor(address)){
        replyTemperature(address);
        return;
    }
    if(address == SAVE_ADDRESS){
        if(store() != 0){
            emit sigFailure("无法写入本机配置");
            return;
        }
    }else if(command == WRITE_REGISTER){
        m_registers[address - FIRST_CHANNEL] = static_cast<char>(value);
    }else{
        value = static_cast<uint8_t>(m_registers.at(address - FIRST_CHANNEL));
        buildFrame(command, address, value, frame);
    }

    constexpr int32_t faultChannel = 3;

    if(address==faultChannel && command==WRITE_REGISTER && m_fault!=NONE){
        const auto fault = m_fault;

        m_fault = NONE;
        if(fault == TIMEOUT){
            return;
        }
        frame.back() ^= 1;
    }

    const auto data = reinterpret_cast<const char *>(frame.data());
    const QByteArray reply(data, FRAME_SIZE);

    QTimer::singleShot(0, this, [this, reply](){
        emit sigBytes(reply);
    });
}
