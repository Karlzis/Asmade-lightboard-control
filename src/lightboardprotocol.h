/**
 * @file src/lightboardprotocol.h
 * @brief 功能：声明 5V 和 24V 灯光控制板共用的寄存器报文接口。
 * @author Codex
 * @date 2026-12-24
 * CopyRight (C) Asmade
 */

#ifndef LIGHTBOARDPROTOCOL_H
#define LIGHTBOARDPROTOCOL_H

#include <array>
#include <stdint.h>

namespace LightboardProtocol{

enum Command_e : uint8_t{
    READ_REGISTER = 0x03,
    WRITE_REGISTER = 0x06,
    CHECKSUM_REJECTED = 0xFF
};

enum Limit_e{
    FIRST_CHANNEL = 1,
    CHANNEL_COUNT = 8,
    SWITCH_ADDRESS = 0x09,
    SAVE_ADDRESS = 0x0A,
    MAX_BRIGHTNESS = 255,
    FRAME_SIZE = 5
};

enum Result_e{
    OK = 0,
    INVALID_ADDRESS = -1,
    INVALID_COMMAND = -2,
    INVALID_LENGTH = -3,
    BOARD_REJECTED = -4,
    UNEXPECTED_RESPONSE = -5,
    INVALID_CHECKSUM = -6
};

using Frame = std::array<uint8_t, FRAME_SIZE>;

int32_t buildFrame(const Command_e &command, const int32_t &address,
                   const uint8_t &value, Frame &frame,
                   const bool &isHighFirst = false);
int32_t parseResponse(const uint8_t *data, const int32_t &size,
                      const Frame &request, uint8_t &value,
                      const bool &isHighFirst = false);

}

#endif
