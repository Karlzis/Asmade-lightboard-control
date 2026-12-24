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
    VALUE_INDEX,
    CHECKSUM_HIGH_INDEX,
    CHECKSUM_LOW_INDEX
};

enum Checksum_e : uint16_t{
    CRC_INITIAL = 0xFFFF,
    CRC_POLYNOMIAL = 0xA001,
    LOW_BYTE_MASK = 0xFF,
    BYTE_BITS = 8
};

uint16_t getChecksum(const uint8_t *data)
{
    uint16_t checksum = CRC_INITIAL;

    for(int32_t index = 0; index < CHECKSUM_HIGH_INDEX; ++index){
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

}

/*
 * 生成寄存器请求或模拟回复，校验码按板卡协议高字节在前。
 * @command：读写命令。
 * @address：寄存器地址，范围为 1 至 10。
 * @value：寄存器值或读请求预留值。
 * @frame：生成的报文。
 * 返回：0 表示成功，负数表示输入无效。
 */
int32_t buildFrame(const Command_e &command, const int32_t &address,
                   const uint8_t &value, Frame &frame)
{
    if(address<FIRST_CHANNEL || address>SAVE_ADDRESS){
        return INVALID_ADDRESS;
    }
    if((command!=READ_REGISTER && command!=WRITE_REGISTER)
        || (command==READ_REGISTER && address==SAVE_ADDRESS)){
        return INVALID_COMMAND;
    }

    frame[COMMAND_INDEX] = command;
    frame[ADDRESS_INDEX] = static_cast<uint8_t>(address);
    frame[VALUE_INDEX]   = value;

    const uint16_t checksum = getChecksum(frame.data());

    frame[CHECKSUM_HIGH_INDEX] = static_cast<uint8_t>(checksum >> BYTE_BITS);
    frame[CHECKSUM_LOW_INDEX]  = static_cast<uint8_t>(
        checksum & LOW_BYTE_MASK);
    return OK;
}

/*
 * 检查回复的长度、命令、地址及校验码。
 * @data：回复字节，可为空。
 * @size：收到的字节数。
 * @request：对应的请求报文。
 * @value：校验成功后写入板卡返回的数据。
 * 返回：0 表示成功，负数表示错误类型。
 */
int32_t parseResponse(const uint8_t *data, const int32_t &size,
                      const Frame &request, uint8_t &value)
{
    if(data==nullptr || size<=0){
        return INVALID_LENGTH;
    }
    if(data[COMMAND_INDEX] == CHECKSUM_REJECTED){
        return BOARD_REJECTED;
    }
    if(size != FRAME_SIZE){
        return INVALID_LENGTH;
    }
    if(data[COMMAND_INDEX]!=request[COMMAND_INDEX]
        || data[ADDRESS_INDEX]!=request[ADDRESS_INDEX]){
        return UNEXPECTED_RESPONSE;
    }

    const uint16_t checksum = (data[CHECKSUM_HIGH_INDEX] << BYTE_BITS)
        | data[CHECKSUM_LOW_INDEX];

    if(checksum != getChecksum(data)){
        return INVALID_CHECKSUM;
    }

    value = data[VALUE_INDEX];
    return OK;
}

}
