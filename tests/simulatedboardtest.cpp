/**
 * @file tests/simulatedboardtest.cpp
 * @brief 功能：验证两类模拟板卡的调光、开关、故障和存储隔离。
 * @author Codex
 * @date 2026-12-24
 * CopyRight (C) Asmade
 */

#include "boardsession.h"
#include "simulatedboard.h"

#include <QtTest>

using namespace LightboardProtocol;

class SimulatedBoardTest : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void onFiveVolt();
    void onFullSwitch();
    void onFault();
    void onSensors();
    void onDiagnostics();
    void onBoardStatus();

private:
    void attach(const bool &isFiveVolt, const QString &port);
    bool isDone();

    BoardSession m_session;
    SimulatedBoard *m_board = nullptr;
    QTemporaryDir m_dir;
    QSignalSpy m_spy{&m_session, &BoardSession::sigDone};
    QVector<int> m_values = QVector<int>(SWITCH_ADDRESS + 1);
};

void SimulatedBoardTest::initTestCase()
{
    QVERIFY(m_dir.isValid());
    QCoreApplication::setOrganizationName("Test");
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope,
                       m_dir.path());
    connect(&m_session, &BoardSession::sigValue,
            this, [this](int address, int value){
        m_values[address] = value;
    });
}

bool SimulatedBoardTest::isDone()
{
    return m_spy.wait(2000)
        && m_spy.takeLast().first().toStringList().isEmpty();
}

void SimulatedBoardTest::attach(const bool &isFiveVolt, const QString &port)
{
    m_session.stop();
    delete m_board;
    m_board = new SimulatedBoard(isFiveVolt, port, this);
    connect(&m_session, &BoardSession::sigSend,
            m_board, &SimulatedBoard::onSend);
    connect(m_board, &SimulatedBoard::sigBytes,
            &m_session, &BoardSession::onBytes);
    connect(m_board, &SimulatedBoard::sigFailure,
            &m_session, &BoardSession::onFailure);
    m_session.start({isFiveVolt, false, 0, 100});
    QVERIFY(isDone());
    m_session.setLevel(3, 64);
    QVERIFY(isDone());

    auto expected = m_values;

    expected[3] = 128;
    m_session.setLevel(3, 128);
    QVERIFY(isDone());
    m_session.readAll();
    QVERIFY(isDone());
    QCOMPARE(m_values, expected);
}

void SimulatedBoardTest::onFiveVolt()
{
    attach(true, "COM3");
    m_session.setSwitches(0xFF, false);
    QVERIFY(isDone());
    m_session.setAll(100);
    QVERIFY(isDone());
    QCOMPARE(m_values[SWITCH_ADDRESS], 0x0F);
    for(int32_t i = FIRST_CHANNEL; i <= CHANNEL_COUNT; ++i){
        QCOMPARE(m_values[i], 100);
    }
    m_session.save();
    QVERIFY(isDone());
    m_session.setAll(0);
    QVERIFY(isDone());
    attach(true, "COM5");
    QVERIFY(m_values[1] != 100);
    attach(false, "COM3");
    QVERIFY(m_values[1] != 100);
    attach(true, "COM3");
    QCOMPARE(m_values[1], 100);
    QCOMPARE(m_values[SWITCH_ADDRESS], 0x0F);
}

void SimulatedBoardTest::onFullSwitch()
{
    attach(false, "COM3");
    m_session.setLevel(6, 180);
    QVERIFY(isDone());
    m_session.setSwitches(0xFF, false);
    QVERIFY(isDone());
    m_session.setSwitches(0x80, true);
    QVERIFY(isDone());
    QCOMPARE(m_values[SWITCH_ADDRESS], 0x80);
    m_session.setSwitches(0x20, true);
    QVERIFY(isDone());
    m_session.readAll();
    QVERIFY(isDone());
    QCOMPARE(m_values[6], 180);
    QCOMPARE(m_values[SWITCH_ADDRESS], 0xA0);
}

void SimulatedBoardTest::onSensors()
{
    QSignalSpy sensors(&m_session, &BoardSession::sigTemperature);

    attach(false, "COM5");
    m_session.readTemperatures();
    QVERIFY(!m_session.isBusy());
    attach(true, "COM5");

    const auto levels = m_values;

    m_session.readTemperatures();
    QVERIFY(isDone());
    QCOMPARE(sensors.count(), SENSOR_COUNT);
    for(int32_t i = 0; i < SENSOR_COUNT; ++i){
        const int value = sensors[i].last().toInt();

        QCOMPARE(sensors[i].first().toInt(), i);
        QVERIFY(value>200 && value<400);
    }
    QCOMPARE(m_values, levels);
}

void SimulatedBoardTest::onDiagnostics()
{
    QSignalSpy spy(&m_session, &BoardSession::sigDiagnostic);

    attach(false, "COM8");
    m_session.readDiagnostics();
    QVERIFY(!m_session.isBusy());
    QVERIFY(spy.isEmpty());
    attach(true, "COM8");
    m_session.setSwitches(0xF0, false);
    QVERIFY(isDone());

    const auto levels = m_values;

    m_session.readDiagnostics();
    QVERIFY(isDone());
    QCOMPARE(spy.size(), CHANNEL_COUNT + 3);
    QCOMPARE(spy[0].last().toInt(), 2444);
    QCOMPARE(spy[1].last().toInt(), 5580);
    QCOMPARE(spy[2].last().toInt(), 0);
    for(int32_t i = 0; i < CHANNEL_COUNT; ++i){
        QCOMPARE(spy[i + 3].first().toInt(), FIRST_FEEDBACK + i);
        QCOMPARE(spy[i + 3].last().toInt(), i < 4 ? levels[i + 1] : 0);
    }
    QCOMPARE(m_values, levels);
}

void SimulatedBoardTest::onBoardStatus()
{
    QSignalSpy spy(&m_session, &BoardSession::sigDiagnostic);

    attach(false, "COM8");

    const auto levels = m_values;

    m_session.readBoardStatus();
    QVERIFY(isDone());
    QCOMPARE(spy.takeFirst(), QVariantList({0x17, 0}));
    m_board->setBoardStatus(0xA55);
    m_session.readBoardStatus();
    QVERIFY(isDone());
    QCOMPARE(spy.takeFirst(), QVariantList({0x17, 0xA55}));
    QCOMPARE(m_values, levels);
    attach(true, "COM8");
    m_session.readBoardStatus();
    QVERIFY(!m_session.isBusy() && spy.isEmpty());
}

void SimulatedBoardTest::onFault()
{
    attach(false, "COM5");
    for(auto fault : {SimulatedBoard::TIMEOUT, SimulatedBoard::BAD_CRC}){
        m_board->setFault(fault);
        m_session.setAll(125);
        QVERIFY(m_spy.wait(2000));
        QCOMPARE(m_spy.takeLast().first().toStringList().size(), 1);
        QCOMPARE(m_values[3], -1);
        QCOMPARE(m_values[8], 125);
        m_session.readAll();
        QVERIFY(isDone());
        QCOMPARE(m_values[3], 125);
    }
}

QTEST_GUILESS_MAIN(SimulatedBoardTest)
#include "simulatedboardtest.moc"
