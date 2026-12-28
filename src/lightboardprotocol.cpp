/**
 * @file src/lightboardprotocol.cpp
 * @brief 功能：编码寄存器请求并校验控制板回复。
 * @author Codex
 * @date 2026-12-24
 * CopyRight (C) Asmade
 */

#include "lightboardprotocol.h"

namespace LightboardProtocol{

namespace{

enum Field_e{
    COMMAND_INDEX,
    ADDRESS_INDEX,
    VALUE_INDEX
};

enum Checksum_e : uint16_t{
    CRC_INITIAL = 0xFFFF,
    CRC_POLYNOMIAL = 0xA001,
    LOW_BYTE_MASK = 0xFF,
    BYTE_BITS = 8,
    CRC_BYTES = 2
};

uint16_t getChecksum(const uint8_t *data, const int32_t &size)
{
    uint16_t checksum = CRC_INITIAL;

    for(int32_t index = 0; index < size - CRC_BYTES; ++index){
        checksum ^= data[index];
        for(int32_t bit = 0; bit < BYTE_BITS; ++bit){
            const bool isOdd = ((checksum & 1) != 0);

            checksum >>= 1;
            if(isOdd){
                checksum ^= CRC_POLYNOMIAL;
            }
        }
    }

    return checksum;
}

void appendChecksum(uint8_t *data, const int32_t &size,
                    const bool &isHighFirst)
{
    const auto checksum = getChecksum(data, size);
    const auto high = static_cast<uint8_t>(checksum >> BYTE_BITS);
    const auto low  = static_cast<uint8_t>(checksum & LOW_BYTE_MASK);

    data[size - CRC_BYTES] = isHighFirst ? high : low;
    data[size - 1] = isHighFirst ? low : high;
}

}

bool isSensor(const int32_t &address)
{
    return address>=FIRST_SENSOR && address<FIRST_SENSOR+SENSOR_COUNT;
}

bool isFeedback(const int32_t &address)
{
    return address>=FIRST_FEEDBACK && address<FIRST_FEEDBACK+CHANNEL_COUNT;
}

bool isDiagnostic(const int32_t &address)
{
    return address==ALARM_ADDRESS || address==BUS_VOLTAGE
        || address==OUTPUT_VOLTAGE || isFeedback(address);
}

int32_t responseSize(const int32_t &address)
{
    if(address==BUS_VOLTAGE || address==OUTPUT_VOLTAGE){
        return VOLTAGE_FRAME_SIZE;
    }
    return isSensor(address) || isFeedback(address) ? SENSOR_FRAME_SIZE
                                                    : FRAME_SIZE;
}

/*
 * 生成模拟诊断回复，电压和通道反馈的首个数据字节仅用低四位。
 * @address：只读诊断地址。
 * @reading：原始读数。
 * @frame：仅前 responseSize(address) 字节有效。
 * @isHighFirst：CRC 高字节是否在前。
 * 返回：成功为 0，地址或数值无效时返回负数。
 */
int32_t buildDiagnosticReply(const int32_t &address, const uint32_t &reading,
                             DiagnosticFrame &frame, const bool &isHighFirst)
{
    if(!isDiagnostic(address)){
        return INVALID_ADDRESS;
    }
    if((address==ALARM_ADDRESS && reading>MAX_ALARM_CODE)
        || (isFeedback(address) && reading>MAX_FEEDBACK)
        || reading>MAX_VOLTAGE){
        return INVALID_DATA;
    }

    const auto size = responseSize(address);
    auto value = reading;

    frame[COMMAND_INDEX] = READ_REGISTER;
    frame[ADDRESS_INDEX] = static_cast<uint8_t>(address);
    for(int32_t i = size - CRC_BYTES - 1; i >= VALUE_INDEX; --i){
        frame[i] = static_cast<uint8_t>(value & LOW_BYTE_MASK);
        value >>= BYTE_BITS;
    }
    appendChecksum(frame.data(), size, isHighFirst);
    return OK;
}

/*
 * 生成温度模拟回复，数据高字节在前，与 CRC 顺序无关。
 * @address：温度寄存器地址。
 * @reading：未经换算的 16 位读数。
 * @frame：生成的六字节回复。
 * @isHighFirst：CRC 是否高字节在前。
 * 返回：成功为 0，地址无效为负数。
 */
int32_t buildSensorReply(const int32_t &address, const uint16_t &reading,
                         SensorFrame &frame, const bool &isHighFirst)
{
    if(!isSensor(address)){
        return INVALID_ADDRESS;
    }
    frame[COMMAND_INDEX] = READ_REGISTER;
    frame[ADDRESS_INDEX] = static_cast<uint8_t>(address);
    frame[VALUE_INDEX] = static_cast<uint8_t>(reading >> BYTE_BITS);
    frame[VALUE_INDEX + 1] = static_cast<uint8_t>(reading & LOW_BYTE_MASK);
    appendChecksum(frame.data(), SENSOR_FRAME_SIZE, isHighFirst);
    return OK;
}

/*
 * 生成寄存器请求或模拟回复，默认采用实测的低字节在前格式。
 * @command：读写命令。
 * @address：灯光、温度或诊断寄存器地址。
 * @value：寄存器值或读请求预留值。
 * @frame：生成的报文。
 * @isHighFirst：是否按高字节在前的顺序发送 CRC。
 * 返回：0 表示成功，负数表示输入无效。
 */
int32_t buildFrame(const Command_e &command, const int32_t &address,
                   const uint8_t &value, Frame &frame,
                   const bool &isHighFirst)
{
    const bool isReadOnly = isSensor(address) || isDiagnostic(address);

    if((address<FIRST_CHANNEL || address>SAVE_ADDRESS) && !isReadOnly){
        return INVALID_ADDRESS;
    }
    if((command!=READ_REGISTER && command!=WRITE_REGISTER)
        || (command==READ_REGISTER && address==SAVE_ADDRESS)
        || (command==WRITE_REGISTER && isReadOnly)){
        return INVALID_COMMAND;
    }

    frame[COMMAND_INDEX] = command;
    frame[ADDRESS_INDEX] = static_cast<uint8_t>(address);
    frame[VALUE_INDEX]   = value;

    appendChecksum(frame.data(), FRAME_SIZE, isHighFirst);
    return OK;
}

/*
 * 检查回复的长度、命令、地址及校验码。
 * @data：回复字节，可为空。
 * @size：收到的字节数。
 * @request：对应的请求报文。
 * @value：校验成功后写入板卡返回的数据。
 * @isHighFirst：是否按高字节在前的顺序校验 CRC。
 * 返回：0 表示成功，负数表示错误类型。
 */
int32_t parseResponse(const uint8_t *data, const int32_t &size,
                      const Frame &request, uint32_t &value,
                      const bool &isHighFirst)
{
    if(data==nullptr || size<=0){
        return INVALID_LENGTH;
    }
    if(data[COMMAND_INDEX] == CHECKSUM_REJECTED){
        return BOARD_REJECTED;
    }
    if(size<FRAME_SIZE || size!=responseSize(data[ADDRESS_INDEX])){
        return INVALID_LENGTH;
    }
    if(data[COMMAND_INDEX]!=request[COMMAND_INDEX]
        || data[ADDRESS_INDEX]!=request[ADDRESS_INDEX]){
        return UNEXPECTED_RESPONSE;
    }

    const auto high = data[size - (isHighFirst ? CRC_BYTES : 1)];
    const auto low  = data[size - (isHighFirst ? 1 : CRC_BYTES)];
    const uint16_t checksum = (high << BYTE_BITS) | low;

    if(checksum != getChecksum(data, size)){
        return INVALID_CHECKSUM;
    }

    const auto address = data[ADDRESS_INDEX];
    uint32_t reading = 0;

    for(int32_t i = VALUE_INDEX; i < size - CRC_BYTES; ++i){
        reading = (reading << BYTE_BITS) | data[i];
    }
    if((isFeedback(address) && reading>MAX_FEEDBACK)
        || (size==VOLTAGE_FRAME_SIZE && reading>MAX_VOLTAGE)){
        return INVALID_DATA;
    }
    value = reading;
    return OK;
}

}
