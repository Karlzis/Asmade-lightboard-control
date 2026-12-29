/**
 * @file tests/boardsessiontest.cpp
 * @brief 功能：验证报文顺序、分段接收、批量失败与断开清理。
 * @author Codex
 * @date 2026-12-24
 * CopyRight (C) Asmade
 */

#include "boardsession.h"

#include <QtTest>

using namespace LightboardProtocol;

namespace{

QByteArray response(const int32_t &address, const uint8_t &value)
{
    Frame frame = {};

    buildFrame(READ_REGISTER, address, value, frame);
    return QByteArray(reinterpret_cast<const char *>(frame.data()),
                      FRAME_SIZE);
}

}

class BoardSessionTest : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();
    void onPartialFailure();
    void onTemperatures();
    void onDiagnostics();
    void onBoardStatus();
    void onLateReply();
    void onSerialGap();
    void onMaskedSwitch();
    void onTimeout();
    void onDisconnect();
    void onSave();

private:
    BoardSession m_session;
    QSignalSpy m_spySend{&m_session, &BoardSession::sigSend};
    QSignalSpy m_spyValue{&m_session, &BoardSession::sigValue};
    QSignalSpy m_spyDone{&m_session, &BoardSession::sigDone};
};

void BoardSessionTest::init()
{
    m_session.start({true, true, 0xAA, 100});
    for(int32_t i = FIRST_CHANNEL; i <= SWITCH_ADDRESS; ++i){
        const auto bytes = response(i, 0);

        QCOMPARE(m_spySend.count(), 1);
        QCOMPARE(m_spySend.takeFirst().first().toByteArray(), bytes);
        m_session.onBytes(bytes.left(2));
        QVERIFY(m_spySend.isEmpty());
        m_session.onBytes(bytes.mid(2));
    }
    QCOMPARE(m_spyDone.count(), 1);
    QCOMPARE(m_spyValue.last().last().toInt(), 255);
    m_spyDone.clear();
    m_spyValue.clear();
}

void BoardSessionTest::cleanup()
{
    m_session.stop();
    m_spySend.clear();
    m_spyValue.clear();
    m_spyDone.clear();
}

void BoardSessionTest::onTemperatures()
{
    QSignalSpy values(&m_session, &BoardSession::sigTemperature);
    const auto data = QByteArray::fromHex("0311089ad7ce");

    m_session.readTemperatures();
    m_session.readTemperatures();
    m_session.setAll(100);
    QCOMPARE(m_spySend.count(), 1);
    QCOMPARE(m_spySend.first().first().toByteArray(),
             QByteArray::fromHex("0311008d90"));
    m_session.onBytes(response(1, 0) + data.left(5));
    QVERIFY(values.isEmpty());
    m_session.onBytes(data.right(1));
    QCOMPARE(values.first().last().toInt(), 2202);
    m_session.onBytes(QByteArray::fromHex("0312089a27cf"));
    QCOMPARE(values.last().last().toInt(), -1);
    m_session.onBytes(QByteArray::fromHex("03130894f7ca"));
    m_session.onBytes(QByteArray::fromHex("0314089c47cd"));
    QCOMPARE(values.size(), SENSOR_COUNT);
    QCOMPARE(values.last().first().toInt(), SENSOR_COUNT - 1);
    QCOMPARE(values.last().last().toInt(), 2204);
    QCOMPARE(m_spyDone.first().first().toStringList().size(), 1);
    QVERIFY(m_spyValue.isEmpty());
    m_session.readTemperatures();
    m_session.cancelTemperatures();
    m_session.onBytes(data);
    QVERIFY(!m_session.isBusy());
    QCOMPARE(values.size(), SENSOR_COUNT);
    m_session.readAll();
    m_session.cancelTemperatures();
    QVERIFY(m_session.isBusy());
}

void BoardSessionTest::onDiagnostics()
{
    QSignalSpy spy(&m_session, &BoardSession::sigDiagnostic);
    const auto bus = QByteArray::fromHex("0331098c565a");
    const auto bad = QByteArray::fromHex("033216622e27");

    m_session.readDiagnostics();
    m_session.save();
    m_session.readDiagnostics();
    QCOMPARE(m_spySend.size(), 1);
    QCOMPARE(m_spySend.first().first().toByteArray(),
             QByteArray::fromHex("0331009450"));
    m_session.onBytes(response(1, 2) + bus.left(3));
    QVERIFY(spy.isEmpty());
    m_session.onBytes(bus.mid(3));
    QCOMPARE(spy.last().last().toInt(), 2444);
    m_session.onBytes(bad);
    QCOMPARE(spy.last().last().toInt(), -1);
    m_session.onBytes(QByteArray::fromHex("030c07c502"));
    QCOMPARE(spy.last().last().toInt(), 7);
    m_session.onBytes(QByteArray::fromHex("0321ff"));
    QCOMPARE(spy.size(), 3);
    m_session.onBytes(QByteArray::fromHex("d9d0"));
    QCOMPARE(spy.last().last().toInt(), 255);
    QVERIFY(spy.wait(1000));
    QCOMPARE(spy.last().first().toInt(), FIRST_FEEDBACK + 1);
    QCOMPARE(spy.last().last().toInt(), -1);
    for(int32_t i = 2; i < CHANNEL_COUNT; ++i){
        DiagnosticFrame data = {};
        const auto address = FIRST_FEEDBACK + i;

        QCOMPARE(buildDiagnosticReply(address, i, data), int32_t(OK));
        m_session.onBytes(QByteArray(reinterpret_cast<char *>(data.data()),
                                     responseSize(address)));
        QCOMPARE(spy.last().last().toInt(), i);
    }
    QCOMPARE(m_spyDone.size(), 1);
    QCOMPARE(m_spyDone.first().first().toStringList().size(), 2);
    QCOMPARE(m_spySend.size(), CHANNEL_COUNT + 3);
    for(const auto &sent : m_spySend){
        const auto request = sent.first().toByteArray();

        QCOMPARE(request.at(0), char(READ_REGISTER));
        QVERIFY(isDiagnostic(request.at(1)));
    }
    QVERIFY(m_spyValue.isEmpty());
    m_session.readDiagnostics();
    m_session.stop();
    m_session.onBytes(bus);
    QCOMPARE(spy.size(), CHANNEL_COUNT + 3);
}

void BoardSessionTest::onBoardStatus()
{
    QSignalSpy spy(&m_session, &BoardSession::sigDiagnostic);
    const auto data = QByteArray::fromHex("03170a5576fb");

    m_session.readBoardStatus();
    QVERIFY(m_spySend.isEmpty());
    m_session.start({false, false, 0, 100}, false);
    m_session.readBoardStatus();
    m_session.readBoardStatus();
    m_session.save();
    QCOMPARE(m_spySend.size(), 1);
    QCOMPARE(m_spySend.first().first().toByteArray(),
             QByteArray::fromHex("0317008e30"));
    m_session.onBytes(response(1, 10) + data.left(5));
    QVERIFY(spy.isEmpty());
    m_session.onBytes(data.right(1));
    QCOMPARE(spy.takeFirst(), QVariantList({0x17, 0xA55}));
    m_session.readBoardStatus();
    m_session.onBytes(QByteArray::fromHex("03170a5576fa"));
    QCOMPARE(spy.takeFirst(), QVariantList({0x17, -1}));
    m_session.readBoardStatus();
    QVERIFY(spy.wait(1000));
    QCOMPARE(spy.takeFirst(), QVariantList({0x17, -1}));
    m_session.readBoardStatus();
    m_session.stop();
    m_session.onBytes(data);
    QVERIFY(spy.isEmpty() && m_spyValue.isEmpty());
    QCOMPARE(m_spySend.size(), 4);
}

void BoardSessionTest::onPartialFailure()
{
    m_session.setAll(128);
    for(int32_t i = FIRST_CHANNEL; i <= CHANNEL_COUNT; ++i){
        const auto ack = m_spySend.takeFirst().first().toByteArray();

        QCOMPARE(ack.left(3), QByteArray::fromHex("06")
                 + char(i) + char(128));
        m_session.onBytes(ack);
        QCOMPARE(m_spySend.takeFirst().first().toByteArray(), response(i, 0));

        auto data = response(i, i == 4 ? 127 : 128);

        if(i == 3){
            data[FRAME_SIZE - 1] = data.at(FRAME_SIZE - 1) ^ 1;
        }
        m_session.onBytes(data);
    }
    const auto errors = m_spyDone.first().first().toStringList();

    QCOMPARE(errors.size(), 2);
    QVERIFY(errors[0].contains("CH3") && errors[0].contains("CRC"));
    QVERIFY(errors[1].contains("CH4") && errors[1].contains("不一致"));
    QCOMPARE(m_spyValue.at(2).last().toInt(), -1);
    QCOMPARE(m_spyValue.last().last().toInt(), 128);
}

void BoardSessionTest::onLateReply()
{
    m_session.setLevel(4, 100);
    m_session.onBytes(response(3, 0));
    QVERIFY(m_spyDone.isEmpty());
    QCOMPARE(m_spySend.size(), 1);
    m_session.onBytes(m_spySend.first().first().toByteArray());
    m_session.onBytes(response(3, 100) + response(4, 100).left(2));
    QVERIFY(m_spyDone.isEmpty());
    m_session.onBytes(response(4, 100).mid(2));
    QCOMPARE(m_spyDone.size(), 1);
    QVERIFY(m_spyDone.first().first().toStringList().isEmpty());
    QCOMPARE(m_spyValue.first().last().toInt(), 100);
}

void BoardSessionTest::onSerialGap()
{
    BoardOptions_t options;
    const auto rejected = QByteArray::fromHex("ff01005080");

    options.isSerial = true;
    m_session.start(options);
    QCOMPARE(m_spySend.count(), 0);
    QVERIFY(m_spySend.wait(1000));
    m_session.onBytes(rejected);
    QVERIFY(m_spySend.wait(1000));
    QCOMPARE(m_spySend.at(0), m_spySend.at(1));
    m_session.onBytes(rejected);
    QVERIFY(m_spySend.wait(1000));
    QCOMPARE(m_spySend.last().first().toByteArray(), response(2, 0));
    m_session.onBytes(response(2, 0));
    m_session.stop();
    QVERIFY(!m_spySend.wait(100));
}

void BoardSessionTest::onMaskedSwitch()
{
    m_session.setSwitches(0x0F, true);
    QVERIFY(m_spySend.isEmpty());
    m_session.setSwitches(0xFF, false);
    m_session.onBytes(response(SWITCH_ADDRESS, 0x05));
    QCOMPARE(m_spySend.count(), 2);

    const auto write = m_spySend.last().first().toByteArray();

    QCOMPARE(write.left(3), QByteArray::fromHex("0609f5"));
    m_session.onBytes(write);
    m_session.onBytes(response(SWITCH_ADDRESS, 0xF5));
    QCOMPARE(m_spyValue.last().last().toInt(), 0x0A);
}

void BoardSessionTest::onTimeout()
{
    m_session.setLevel(3, 128);
    m_session.onBytes(QByteArray::fromHex("0603"));
    QVERIFY(m_spyDone.wait(1000));
    QVERIFY(m_spyDone.first().first().toStringList().first().contains("超时"));
    QVERIFY(!m_session.isBusy());
}

void BoardSessionTest::onDisconnect()
{
    m_session.setAll(0);
    m_session.onBytes(QByteArray::fromHex("06"));
    m_session.stop();
    m_session.onBytes(m_spySend.first().first().toByteArray());
    m_session.save();
    QCOMPARE(m_spySend.count(), 1);
    QVERIFY(m_spyDone.isEmpty());
    QVERIFY(!m_session.isBusy());
}

void BoardSessionTest::onSave()
{
    m_session.save();
    QCOMPARE(m_spySend.first().first().toByteArray().left(3),
             QByteArray::fromHex("060aaa"));
    m_session.onBytes(QByteArray::fromHex("ff"));
    QVERIFY(!m_spyDone.first().first().toStringList().isEmpty());
}

QTEST_GUILESS_MAIN(BoardSessionTest)
#include "boardsessiontest.moc"
