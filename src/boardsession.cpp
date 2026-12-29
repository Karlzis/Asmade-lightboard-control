/**
 * @file src/boardsession.cpp
 * @brief 功能：串行执行寄存器任务，按通道报告确认结果。
 * @author Codex
 * @date 2026-12-24
 * CopyRight (C) Asmade
 */

#include "boardsession.h"

using namespace LightboardProtocol;

namespace{

enum Mask_e{
    ALL_BITS = 0xFF,
    UPPER_BITS = 0xF0
};

QString targetName(const int32_t &address)
{
    if(address == BOARD_STATUS){
        return "板卡状态 P17";
    }
    if(address == ALARM_ADDRESS){
        return "报警码 P0C";
    }
    if(address==BUS_VOLTAGE || address==OUTPUT_VOLTAGE){
        return address == BUS_VOLTAGE ? "输入电压 P31" : "输出电压 P32";
    }
    if(isFeedback(address)){
        return QString("CH%1 反馈").arg(address - FIRST_FEEDBACK + 1);
    }
    if(isSensor(address)){
        return QString("温度 %1").arg(address - FIRST_SENSOR + 1);
    }
    if(address == SWITCH_ADDRESS){
        return "通道开关";
    }
    if(address == SAVE_ADDRESS){
        return "保存参数";
    }
    return QString("CH%1").arg(address);
}

QString errorText(const int32_t &result)
{
    switch(result){
    case BOARD_REJECTED:
        return "板卡拒绝指令 (FF)";
    case INVALID_CHECKSUM:
        return "CRC 校验失败";
    case INVALID_DATA:
        return "数据位宽与协议不符";
    case UNEXPECTED_RESPONSE:
        return "回复命令或地址不符";
    default:
        return "报文长度错误";
    }
}

}

void BoardSession::start(const BoardOptions_t &options,
                         const bool &canReadLights)
{
    stop();
    m_options = options;
    m_isOpen  = true;
    m_gap.setSingleShot(true);
    m_gap.setTimerType(Qt::PreciseTimer);
    connect(&m_gap, &QTimer::timeout, this, &BoardSession::onSendReady,
            Qt::UniqueConnection);
    m_timer.setSingleShot(true);
    connect(&m_timer, &QTimer::timeout, this, &BoardSession::onTimeout,
            Qt::UniqueConnection);
    if(canReadLights){
        readAll();
    }
}

void BoardSession::stop()
{
    m_isOpen = false;
    m_gap.stop();
    m_timer.stop();
    m_tasks.clear();
    m_buffer.clear();
    m_errors.clear();
    emit sigBusy(false);
}

bool BoardSession::isBusy() const
{
    return !m_tasks.isEmpty();
}

bool BoardSession::canStart() const
{
    return m_isOpen && !isBusy();
}

void BoardSession::readAll()
{
    if(!canStart()){
        return;
    }
    for(int32_t i = FIRST_CHANNEL; i <= SWITCH_ADDRESS; ++i){
        m_tasks.enqueue({READ, i, 0, 0});
    }
    begin();
}

void BoardSession::readTemperatures()
{
    if(!canStart() || !m_options.isFiveVolt){
        return;
    }
    for(int32_t i = 0; i < SENSOR_COUNT; ++i){
        m_tasks.enqueue({READ, FIRST_SENSOR + i, 0, 0});
    }
    begin();
}

/*
 * 仅在 5V 空闲会话中执行一轮手动诊断，独立于调光回读和温度轮询。
 * 无返回值。
 */
void BoardSession::readDiagnostics()
{
    if(!canStart() || !m_options.isFiveVolt){
        return;
    }
    for(const auto address : {BUS_VOLTAGE, OUTPUT_VOLTAGE, ALARM_ADDRESS}){
        m_tasks.enqueue({READ, address, 0, 0});
    }
    for(int32_t i = 0; i < CHANNEL_COUNT; ++i){
        m_tasks.enqueue({READ, FIRST_FEEDBACK + i, 0, 0});
    }
    begin();
}

void BoardSession::readBoardStatus()
{
    if(!canStart() || m_options.isFiveVolt){
        return;
    }
    m_tasks.enqueue({READ, BOARD_STATUS, 0, 0});
    begin();
}

void BoardSession::cancelTemperatures()
{
    if(!isBusy() || !isSensor(m_tasks.head().address)){
        return;
    }
    m_timer.stop();
    m_gap.stop();
    m_tasks.clear();
    m_buffer.clear();
    m_errors.clear();
    emit sigBusy(false);
}

void BoardSession::setLevel(const int32_t &address, const int32_t &value)
{
    if(!canStart() || address<FIRST_CHANNEL || address>CHANNEL_COUNT
        || value<0 || value>MAX_BRIGHTNESS){
        return;
    }
    m_tasks.enqueue({WRITE, address, static_cast<uint8_t>(value), 0});
    begin();
}

void BoardSession::setAll(const int32_t &value)
{
    if(!canStart() || value<0 || value>MAX_BRIGHTNESS){
        return;
    }
    for(int32_t i = FIRST_CHANNEL; i <= CHANNEL_COUNT; ++i){
        m_tasks.enqueue({WRITE, i, static_cast<uint8_t>(value), 0});
    }
    begin();
}

/*
 * 先读取原值，再按板卡能力和有效电平修改指定开关。
 * @mask：位 0 至 7 对应 CH1 至 CH8。
 * @isOn：指定通道的目标开关状态。
 * 无返回值。
 */
void BoardSession::setSwitches(const uint8_t &mask, const bool &isOn)
{
    const uint8_t allowed = m_options.isFiveVolt ? UPPER_BITS : ALL_BITS;
    const uint8_t bits    = mask & allowed;
    const uint8_t value   = (isOn != m_options.isActiveLow) ? bits : 0;

    if(canStart() && bits!=0){
        m_tasks.enqueue({MODIFY, SWITCH_ADDRESS, value, bits});
        begin();
    }
}

void BoardSession::save()
{
    if(canStart()){
        m_tasks.enqueue({SAVE, SAVE_ADDRESS, m_options.saveByte, 0});
        begin();
    }
}

void BoardSession::begin()
{
    m_errors.clear();
    emit sigBusy(true);
    sendNext();
}

void BoardSession::sendNext()
{
    constexpr int32_t frameGapMs = 30;

    m_hasRetried = false;
    if(m_options.isSerial){
        m_gap.start(frameGapMs);
    }else{
        onSendReady();
    }
}

/*
 * 等待帧间间隔结束后再发送，回复超时从本次发送开始计时。
 * 无返回值。
 */
void BoardSession::onSendReady()
{
    const auto &task   = m_tasks.head();
    const bool isWrite = (task.step==WRITE || task.step==SAVE);
    const auto command = isWrite ? WRITE_REGISTER : READ_REGISTER;
    const auto label   = targetName(task.address);
    const auto action  = isWrite ? QString("写入 %1").arg(task.value)
                                 : QString("读取");

    if(buildFrame(command, task.address, isWrite ? task.value : 0,
                  m_request, m_options.isHighFirst) != OK){
        onFailure("请求参数无效");
        return;
    }

    const auto data = reinterpret_cast<const char *>(m_request.data());
    const QByteArray bytes(data, FRAME_SIZE);

    m_buffer.clear();
    m_timer.start(m_options.timeout);
    emit sigTrace("发送", label + " · " + action, bytes);
    emit sigSend(bytes);
}

/*
 * 忽略前一请求的迟到回复，不延长当前任务的超时时间。
 * @bytes：本次收到的连续字节。
 * 无返回值。
 */
void BoardSession::onBytes(const QByteArray &bytes)
{
    if(!m_timer.isActive() || bytes.isEmpty()){
        return;
    }
    m_buffer.append(bytes);
    while(!m_buffer.isEmpty())
    {
        const auto raw  = m_buffer.constData();
        const auto data = reinterpret_cast<const uint8_t *>(raw);

        const auto length = m_buffer.size() < 2 ? FRAME_SIZE
                                                : responseSize(data[1]);

        if(m_buffer.size()<length && data[0]!=CHECKSUM_REJECTED){
            return;
        }

        uint32_t value  = 0;
        const auto size = qMin(length, m_buffer.size());
        const auto code = parseResponse(data, size, m_request, value,
                                        m_options.isHighFirst);
        const auto name = targetName(m_tasks.head().address);
        const auto info = code == OK ? QString::number(value)
                                     : errorText(code);

        emit sigTrace("接收", name + " · " + info, m_buffer.left(size));
        m_buffer.remove(0, size);
        if(code == UNEXPECTED_RESPONSE){
            continue;
        }
        m_timer.stop();
        if(!m_buffer.isEmpty()){
            emit sigTrace("系统", "忽略多余字节", m_buffer);
        }
        if(code==BOARD_REJECTED && m_options.isSerial && !m_hasRetried
            && m_request.front()==READ_REGISTER){
            m_hasRetried = true;
            emit sigTrace("系统", name + " · 板卡拒绝，重读一次", {});
            m_gap.start();
            return;
        }
        if(code != OK){
            onFailure(errorText(code));
        }else if(isDiagnostic(m_tasks.head().address)){
            emit sigDiagnostic(m_tasks.head().address, value);
            finishTask();
        }else if(isSensor(m_tasks.head().address)){
            emit sigTemperature(m_tasks.head().address - FIRST_SENSOR, value);
            finishTask();
        }else{
            accept(static_cast<uint8_t>(value));
        }
        return;
    }
}

/*
 * 开关更新保留非目标位。普通写入需另发读取指令验证。
 * @value：通过协议校验的回复数据。
 * 无返回值。
 */
void BoardSession::accept(const uint8_t &value)
{
    auto &task = m_tasks.head();

    if(task.step == MODIFY){
        task.value |= value & ~task.mask;
        task.step = WRITE;
        sendNext();
        return;
    }
    if(task.step == WRITE){
        task.step = VERIFY;
        sendNext();
        return;
    }
    if(task.step==VERIFY && task.value!=value){
        onFailure(QString("回读不一致，期望 %1，收到 %2")
                  .arg(task.value).arg(value));
        return;
    }
    if(task.step != SAVE){
        const bool isInverted = (task.address==SWITCH_ADDRESS
                                 && m_options.isActiveLow);

        emit sigValue(task.address, isInverted ? (value ^ ALL_BITS) : value);
    }
    finishTask();
}

void BoardSession::onTimeout()
{
    if(!m_buffer.isEmpty()){
        emit sigTrace("接收", "回复不完整", m_buffer);
    }
    onFailure("等待回复超时");
}

void BoardSession::onFailure(const QString &message)
{
    if(!isBusy()){
        return;
    }
    m_timer.stop();

    const auto address = m_tasks.head().address;
    const auto error   = targetName(address) + " · " + message;

    m_errors.append(error);
    emit sigTrace("错误", error, {});
    if(isDiagnostic(address)){
        emit sigDiagnostic(address, -1);
    }else if(isSensor(address)){
        emit sigTemperature(address - FIRST_SENSOR, -1);
    }else if(address != SAVE_ADDRESS){
        emit sigValue(address, -1);
    }
    finishTask();
}

void BoardSession::finishTask()
{
    m_tasks.dequeue();
    if(isBusy()){
        sendNext();
        return;
    }
    emit sigBusy(false);
    emit sigDone(m_errors);
}
