/**
 * @file tests/lightboardprotocoltest.cpp
 * @brief 功能：验证寄存器报文及异常回复。
 * @author Codex
 * @date 2026-12-24
 * CopyRight (C) Asmade
 */

#include "lightboardprotocol.h"

#include <iostream>

using namespace LightboardProtocol;

int32_t checkResult(const bool &isExpected, const char *message)
{
    if(isExpected){
        return 0;
    }

    std::cerr << message << '\n';
    return 1;
}

int32_t checkBoardStatus()
{
    const Frame read = {0x03, 0x17, 0x00, 0x8E, 0x30};
    const DiagnosticFrame max = {0x03, 0x17, 0x0F, 0xFF, 0xF5, 0xD4};
    const DiagnosticFrame bad = {0x03, 0x17, 0x10, 0x00, 0xBD, 0xA4};
    Frame request = {};
    DiagnosticFrame reply = {};
    uint32_t value = 0;
    int32_t failures = 0;
    auto code = buildFrame(WRITE_REGISTER, BOARD_STATUS, 0, request);

    failures += checkResult(code==INVALID_COMMAND, "P17 is read-only");
    code = buildFrame(READ_REGISTER, BOARD_STATUS, 0, request);
    failures += checkResult(code==OK && request==read, "P17 request");
    code = buildDiagnosticReply(BOARD_STATUS, MAX_BOARD_STATUS, reply);
    failures += checkResult(code==OK && reply==max, "P17 reply");
    code = parseResponse(max.data(), max.size(), request, value);
    failures += checkResult(code==OK && value==4095, "12-bit P17");
    code = parseResponse(bad.data(), bad.size(), request, value);
    failures += checkResult(code==INVALID_DATA && value==4095, "P17 width");
    code = buildDiagnosticReply(BOARD_STATUS, 4096, reply);
    failures += checkResult(code==INVALID_DATA, "P17 overflow");
    code = parseResponse(max.data(), FRAME_SIZE, request, value);
    failures += checkResult(code==INVALID_LENGTH, "P17 truncated");
    buildDiagnosticReply(BOARD_STATUS, 0, reply, true);
    code = parseResponse(reply.data(), reply.size(), request, value, true);
    failures += checkResult(code==OK && value==0, "P17 high CRC");
    return failures;
}

int32_t checkDiagnostics()
{
    const DiagnosticFrame bus = {0x03, 0x31, 0x09, 0x8C, 0x56, 0x5A};
    const DiagnosticFrame out = {0x03, 0x32, 0x16, 0x62, 0x2E, 0x26};
    const Frame feedback = {0x03, 0x21, 0x00, 0x99, 0x90};
    const Frame alarm = {0x03, 0x0C, 0x00, 0x84, 0xC0};
    Frame request = {};
    DiagnosticFrame reply = {};
    uint32_t value = 0;
    int32_t failures = 0;

    for(int32_t i : {0x0C, 0x21, 0x28, 0x31, 0x32}){
        const auto result = buildFrame(WRITE_REGISTER, i, 0, request);

        failures += checkResult(result==INVALID_COMMAND, "diagnostic write");
    }
    for(int32_t i : {0x0B, 0x0D, 0x20, 0x29, 0x30, 0x33}){
        const auto result = buildFrame(READ_REGISTER, i, 0, request);

        failures += checkResult(result==INVALID_ADDRESS, "unknown address");
    }
    buildFrame(READ_REGISTER, BUS_VOLTAGE, 0, request);
    auto code = buildDiagnosticReply(BUS_VOLTAGE, 2444, reply);

    failures += checkResult(code==OK && reply==bus, "voltage wire format");
    code = parseResponse(bus.data(), bus.size(), request, value);
    failures += checkResult(code==OK && value==2444, "Vbus raw");
    code = parseResponse(bus.data(), bus.size()-1, request, value);
    failures += checkResult(code==INVALID_LENGTH, "truncated voltage");
    buildDiagnosticReply(BUS_VOLTAGE, 2444, reply, true);
    code = parseResponse(reply.data(), reply.size(), request, value, true);
    failures += checkResult(code==OK && value==2444, "high CRC");
    buildFrame(READ_REGISTER, OUTPUT_VOLTAGE, 0, request);
    code = parseResponse(out.data(), out.size(), request, value);
    failures += checkResult(code==OK && value==5730, "Vout mV");
    buildFrame(READ_REGISTER, FIRST_FEEDBACK, 0, request);
    code = parseResponse(feedback.data(), feedback.size(), request, value);
    failures += checkResult(code==OK && value==0, "one-byte feedback");
    buildFrame(READ_REGISTER, ALARM_ADDRESS, 0, request);
    code = parseResponse(alarm.data(), alarm.size(), request, value);
    failures += checkResult(code==OK && value==0, "alarm code");
    code = buildDiagnosticReply(FIRST_FEEDBACK, 256, reply);
    failures += checkResult(code==INVALID_DATA, "feedback overflow");
    code = buildDiagnosticReply(OUTPUT_VOLTAGE, 65536, reply);
    failures += checkResult(code==INVALID_DATA, "voltage overflow");
    return failures;
}

int main()
{
    const Frame readCh1      = {0x03, 0x01, 0x00, 0x80, 0x50};
    const Frame readCh8      = {0x03, 0x08, 0x00, 0x86, 0x00};
    const Frame writeMax     = {0x06, 0x08, 0xFF, 0xD6, 0x41};
    const Frame writeZero    = {0x06, 0x01, 0x00, 0x90, 0x51};
    const Frame responseMax  = {0x03, 0x08, 0xFF, 0xC6, 0x40};
    const Frame responseBad  = {0x03, 0x08, 0xFF, 0x40, 0xC6};
    const Frame readSwitch   = {0x03, 0x09, 0x00, 0x87, 0x90};
    const Frame writeSwitch  = {0x06, 0x09, 0xF0, 0x97, 0xD5};
    const Frame save         = {0x06, 0x0A, 0x00, 0x97, 0x61};
    const uint8_t rejected[] = {0xFF};
    const Frame writeCh5     = {0x06, 0x05, 0x08, 0x93, 0x57};
    const Frame readCh5      = {0x03, 0x05, 0x00, 0x82, 0x90};
    const Frame replyCh5     = {0x03, 0x05, 0x08, 0x83, 0x56};
    const Frame highFirst    = {0x03, 0x01, 0x00, 0x50, 0x80};
    Frame request            = {};
    uint32_t value           = 0;
    int32_t failures         = 0;
    int32_t result           = 0;

    result = buildFrame(READ_REGISTER, FIRST_CHANNEL, 0, request);
    failures += checkResult(result==OK && request==readCh1, "read CH1");
    result = buildFrame(READ_REGISTER, CHANNEL_COUNT, 0, request);
    failures += checkResult(result==OK && request==readCh8, "read CH8");
    result = buildFrame(WRITE_REGISTER, FIRST_CHANNEL, 0, request);
    failures += checkResult(result==OK && request==writeZero, "write zero");
    result = buildFrame(WRITE_REGISTER, CHANNEL_COUNT, MAX_BRIGHTNESS,
                        request);
    failures += checkResult(result==OK && request==writeMax, "write max");
    result = buildFrame(WRITE_REGISTER, SAVE_ADDRESS + 1, 0, request);
    failures += checkResult(result == INVALID_ADDRESS, "invalid address");
    result = buildFrame(CHECKSUM_REJECTED, FIRST_CHANNEL, 0, request);
    failures += checkResult(result == INVALID_COMMAND, "invalid command");
    result = buildFrame(READ_REGISTER, SWITCH_ADDRESS, 0, request);
    failures += checkResult(result==OK && request==readSwitch, "read bits");
    result = buildFrame(WRITE_REGISTER, SWITCH_ADDRESS, 0xF0, request);
    failures += checkResult(result==OK && request==writeSwitch, "set bits");
    result = buildFrame(WRITE_REGISTER, SAVE_ADDRESS, 0, request);
    failures += checkResult(result==OK && request==save, "save");
    result = buildFrame(READ_REGISTER, SAVE_ADDRESS, 0, request);
    failures += checkResult(result == INVALID_COMMAND, "write only");

    result = parseResponse(responseMax.data(), FRAME_SIZE, readCh8, value);
    failures += checkResult(result==OK && value==MAX_BRIGHTNESS, "read value");
    result = parseResponse(writeZero.data(), FRAME_SIZE, writeZero, value);
    failures += checkResult(result==OK && value==0, "write acknowledgement");
    result = parseResponse(responseBad.data(), FRAME_SIZE, readCh8, value);
    failures += checkResult(result==INVALID_CHECKSUM && value==0, "bad CRC");
    result = parseResponse(responseMax.data(), FRAME_SIZE, readCh1, value);
    failures += checkResult(result == UNEXPECTED_RESPONSE, "wrong address");
    result = parseResponse(writeMax.data(), FRAME_SIZE, readCh8, value);
    failures += checkResult(result == UNEXPECTED_RESPONSE, "wrong command");
    result = parseResponse(responseMax.data(), FRAME_SIZE - 1, readCh8, value);
    failures += checkResult(result == INVALID_LENGTH, "truncated frame");
    result = parseResponse(rejected, sizeof(rejected), readCh8, value);
    failures += checkResult(result == BOARD_REJECTED, "board rejection");
    result = buildFrame(WRITE_REGISTER, 5, 8, request);
    failures += checkResult(result==OK && request==writeCh5, "24V write");
    result = parseResponse(replyCh5.data(), FRAME_SIZE, readCh5, value);
    failures += checkResult(result==OK && value==8, "24V readback");
    result = buildFrame(READ_REGISTER, 1, 0, request, true);
    failures += checkResult(result==OK && request==highFirst, "high first");
    result = parseResponse(highFirst.data(), FRAME_SIZE, request, value, true);
    failures += checkResult(result==OK && value==0, "high first response");

    const Frame sensor = {0x03, 0x11, 0x00, 0x8D, 0x90};
    const SensorFrame sample = {0x03, 0x11, 0x08, 0x9A, 0xD7, 0xCE};
    const SensorFrame high = {0x03, 0x11, 0x01, 0x2C, 0x28, 0x50};
    SensorFrame reply = {};

    result = buildFrame(READ_REGISTER, FIRST_SENSOR, 0, request);
    failures += checkResult(result==OK && request==sensor, "sensor read");
    result = buildFrame(WRITE_REGISTER, FIRST_SENSOR, 0, request);
    failures += checkResult(result == INVALID_COMMAND, "read-only sensor");
    result = buildSensorReply(FIRST_SENSOR, 2202, reply);
    failures += checkResult(result==OK && reply==sample, "5V sensor reply");
    result = parseResponse(reply.data(), SENSOR_FRAME_SIZE, sensor, value);
    failures += checkResult(result==OK && value==2202, "raw 16-bit value");
    result = parseResponse(reply.data(), FRAME_SIZE, sensor, value);
    failures += checkResult(result == INVALID_LENGTH, "short sensor reply");
    reply[3] ^= 1;
    result = parseResponse(reply.data(), SENSOR_FRAME_SIZE, sensor, value);
    failures += checkResult(result == INVALID_CHECKSUM, "sensor CRC");
    result = parseResponse(high.data(), SENSOR_FRAME_SIZE, sensor, value,
                           true);
    failures += checkResult(result==OK && value==300, "sensor high CRC");
    return failures + checkDiagnostics() + checkBoardStatus();
}
