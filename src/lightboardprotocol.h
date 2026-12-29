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
    ALARM_ADDRESS = 0x0C,
    BOARD_STATUS = 0x17,
    MAX_BOARD_STATUS = 0x0FFF,
    FIRST_FEEDBACK = 0x21,
    BUS_VOLTAGE = 0x31,
    OUTPUT_VOLTAGE = 0x32,
    DIAGNOSTIC_FRAME_SIZE = 6,
    MAX_ALARM_CODE = 15,
    MAX_FEEDBACK = UINT8_MAX,
    MAX_VOLTAGE = UINT16_MAX,
    MAX_BRIGHTNESS = 255,
    FRAME_SIZE = 5,
    FIRST_SENSOR = 0x11,
    SENSOR_COUNT = 4,
    SENSOR_FRAME_SIZE = 6,
    MAX_TENTHS = 1200
};

enum Result_e{
    OK = 0,
    INVALID_ADDRESS = -1,
    INVALID_COMMAND = -2,
    INVALID_LENGTH = -3,
    BOARD_REJECTED = -4,
    UNEXPECTED_RESPONSE = -5,
    INVALID_CHECKSUM = -6,
    INVALID_DATA = -7
};

using Frame = std::array<uint8_t, FRAME_SIZE>;
using SensorFrame = std::array<uint8_t, SENSOR_FRAME_SIZE>;
using DiagnosticFrame = std::array<uint8_t, DIAGNOSTIC_FRAME_SIZE>;

bool isSensor(const int32_t &address);
bool isFeedback(const int32_t &address);
bool isDiagnostic(const int32_t &address);
int32_t responseSize(const int32_t &address);
int32_t buildDiagnosticReply(const int32_t &address, const uint32_t &reading,
                             DiagnosticFrame &frame,
                             const bool &isHighFirst = false);
int32_t buildSensorReply(const int32_t &address, const uint16_t &reading,
                         SensorFrame &frame, const bool &isHighFirst = false);
int32_t buildFrame(const Command_e &command, const int32_t &address,
                   const uint8_t &value, Frame &frame,
                   const bool &isHighFirst = false);
int32_t parseResponse(const uint8_t *data, const int32_t &size,
                      const Frame &request, uint32_t &value,
                      const bool &isHighFirst = false);

}

#endif
