/**
 * @file tests/controlpaneltest.cpp
 * @brief 功能：通过桌面控件验证模拟调光、保存与断开行为。
 * @author Codex
 * @date 2026-12-24
 * CopyRight (C) Asmade
 */

#include "controlpanel.h"
#include "diagnosticview.h"
#include "statusmonitor.h"

#include <QtTest>
#include <QAction>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSerialPort>
#include <QSlider>
#include <QSpinBox>
#include <QTableWidget>
#include <QTextEdit>

class ControlPanelTest : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void onControls();
    void onModeChange();
    void onTemperatureMode();
    void onDiagnostics();
    void onStatusMonitor();
    void onStatusVoltage();
    void onStatusCodes();
    void onBusVoltage();
    void onDiagnosticErrors();
    void onRawValues();
    void onOpenSensors();

private:
    QTemporaryDir m_dir;
};

void ControlPanelTest::initTestCase()
{
    QVERIFY(m_dir.isValid());
    QCoreApplication::setOrganizationName("Test");
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope,
                       m_dir.path());

    QFont font("Microsoft YaHei UI");

    font.setPixelSize(14);
    QApplication::setFont(font);
}

void ControlPanelTest::onControls()
{
    ControlPanel panel;
    auto *wigCh3   = panel.findChild<ChannelStrip *>("ch3");
    auto *pbRead   = panel.findChild<QPushButton *>("pbRead");
    auto *pbSave   = panel.findChild<QPushButton *>("primary");
    auto *pbToggle = panel.findChild<QPushButton *>("pbConnect");
    auto *pbSwitch = wigCh3->findChild<QPushButton *>("pbPower");
    auto *sbLevel  = wigCh3->findChild<QSpinBox *>();
    auto *sldLevel = wigCh3->findChild<QSlider *>();
    auto *teLog    = panel.findChild<QTextEdit *>();
    auto *saBody   = panel.findChild<QScrollArea *>();
    QSignalSpy spy(wigCh3, &ChannelStrip::sigLevel);

    panel.setAttribute(Qt::WA_DontShowOnScreen);
    panel.resize(1366, 768);
    panel.show();
    QTRY_VERIFY(pbSave->isEnabled());
    QCOMPARE(saBody->horizontalScrollBar()->maximum(), 0);
    QCOMPARE(saBody->verticalScrollBar()->maximum(), 0);
    if(qEnvironmentVariableIsSet("ASMADE_CAPTURE")){
        QVERIFY(panel.grab().save("panel.png"));
    }
    QTest::mousePress(sldLevel, Qt::LeftButton, {}, QPoint(32, 24));
    QCOMPARE(spy.count(), 0);
    QTest::mouseRelease(sldLevel, Qt::LeftButton, {}, QPoint(32, 64));
    QCOMPARE(spy.count(), 1);
    QTRY_VERIFY(pbRead->isEnabled());
    sbLevel->setFocus();
    sbLevel->selectAll();
    QTest::keyClicks(sbLevel, "128");
    QCOMPARE(spy.count(), 1);
    QTest::keyClick(sbLevel, Qt::Key_Return);
    QTRY_VERIFY(pbRead->isEnabled());
    QCOMPARE(spy.count(), 2);
    QCOMPARE(sbLevel->value(), 128);
    QVERIFY(wigCh3->findChild<QLabel *>("lblPercent")->text().contains("50"));
    QVERIFY(teLog->toPlainText().contains("06 03 80"));
    pbSave->click();
    QTRY_VERIFY(pbSave->isEnabled());
    wigCh3->findChild<QPushButton *>("pbPlus")->click();
    QTRY_VERIFY(pbRead->isEnabled());
    QCOMPARE(sbLevel->value(), 129);
    pbToggle->click();
    QVERIFY(!pbRead->isEnabled());
    QVERIFY(!sbLevel->isEnabled());
    pbToggle->click();
    QTRY_VERIFY(pbRead->isEnabled());
    QCOMPARE(sbLevel->value(), 128);
    panel.findChild<QPushButton *>("pbFive")->click();
    QTRY_VERIFY(pbRead->isEnabled());
    QCOMPARE(pbSwitch->text(), QString("仅调光"));
    QVERIFY(!pbSwitch->isEnabled());
    panel.findChild<QSpinBox *>("sbMaster")->setValue(100);
    QVERIFY(sbLevel->value() != 100);
    panel.findChild<QPushButton *>("apply")->click();
    QTRY_VERIFY(pbRead->isEnabled());
    QCOMPARE(sbLevel->value(), 100);
}

void ControlPanelTest::onModeChange()
{
    ControlPanel panel;
    auto *actMode  = panel.findChild<QAction *>("actMode");
    auto *pbRead   = panel.findChild<QPushButton *>("pbRead");
    auto *pbToggle = panel.findChild<QPushButton *>("pbConnect");
    auto *cbPort   = panel.findChild<QComboBox *>("cbPort");

    actMode->trigger();
    QVERIFY(!pbRead->isEnabled());
    QVERIFY(!panel.findChild<QSerialPort *>());
    if(cbPort->count() == 0){
        QVERIFY(!pbToggle->isEnabled());
        cbPort->addItem("TEST");
        pbToggle->setEnabled(true);
    }
    QTimer::singleShot(0, &panel, [](){
        auto *wig = QApplication::activeModalWidget();
        auto *dialog = qobject_cast<QDialog *>(wig);

        QVERIFY(dialog);
        dialog->reject();
    });
    pbToggle->click();
    QVERIFY(!panel.findChild<QSerialPort *>());
    QVERIFY(!pbRead->isEnabled());
    actMode->trigger();
    QTRY_VERIFY(pbRead->isEnabled());
    QCOMPARE(cbPort->count(), 3);
}

void ControlPanelTest::onTemperatureMode()
{
    ControlPanel panel;
    auto *pbTemp  = panel.findChild<QPushButton *>("pbMonitoring");
    auto *pbLight = panel.findChild<QPushButton *>("pbLighting");
    auto *pbRead  = panel.findChild<QPushButton *>("pbRead");
    auto *pbOnce  = panel.findChild<QPushButton *>("pbSample");
    auto *pbPause = panel.findChild<QPushButton *>("pbPause");
    auto *pbLink  = panel.findChild<QPushButton *>("pbConnect");
    auto *cbRate  = panel.findChild<QComboBox *>("cbPeriod");
    auto *teLog   = panel.findChild<QTextEdit *>();
    auto *lblTemp = panel.findChild<QLabel *>("lblTemp1");
    auto *wigCh6  = panel.findChild<ChannelStrip *>("ch6");
    auto *pbPower = wigCh6->findChild<QPushButton *>("pbPower");
    auto *sbLevel = wigCh6->findChild<QSpinBox *>();
    auto *saBody  = panel.findChild<QScrollArea *>();

    panel.setAttribute(Qt::WA_DontShowOnScreen);
    panel.resize(1366, 768);
    panel.show();
    QTRY_VERIFY(pbRead->isEnabled());
    QVERIFY(!pbTemp->isVisible());
    panel.findChild<QPushButton *>("pbFive")->click();
    QTRY_VERIFY(pbTemp->isEnabled());
    sbLevel->setValue(149);
    QTRY_VERIFY(pbRead->isEnabled());
    pbPower->click();
    QTRY_VERIFY(pbRead->isEnabled());

    const auto power = pbPower->text();

    teLog->clear();
    pbTemp->click();
    QTRY_VERIFY(pbOnce->isEnabled());
    QVERIFY(!wigCh6->isVisible());
    QVERIFY(lblTemp->text().contains("."));
    QVERIFY(lblTemp->height() >= lblTemp->sizeHint().height());
    QVERIFY(teLog->toPlainText().contains("03 11 00 8D 90"));
    QVERIFY(teLog->toPlainText().contains("03 14 00 8E C0"));
    QCOMPARE(saBody->horizontalScrollBar()->maximum(), 0);
    QCOMPARE(saBody->verticalScrollBar()->maximum(), 0);
    QTRY_VERIFY(teLog->toPlainText().count("发送") >= 8);
    QTRY_VERIFY(pbOnce->isEnabled());
    if(qEnvironmentVariableIsSet("ASMADE_CAPTURE")){
        QVERIFY(panel.grab().save("temperature.png"));
    }
    auto *pbSensor = panel.findChild<QPushButton *>("pbSensor2");

    pbSensor->click();
    QVERIFY(pbSensor->isChecked());
    pbSensor->click();
    QVERIFY(!pbSensor->isChecked());
    pbPause->click();
    teLog->clear();
    QTest::qWait(1150);
    QVERIFY(teLog->toPlainText().isEmpty());
    cbRate->setCurrentIndex(2);
    QCOMPARE(cbRate->currentData().toInt(), 5000);
    pbOnce->click();
    QTRY_VERIFY(pbOnce->isEnabled());
    QCOMPARE(teLog->toPlainText().count("发送"), 4);
    pbPause->click();
    QTRY_VERIFY(pbOnce->isEnabled());
    pbLight->click();
    QVERIFY(wigCh6->isVisible());
    QCOMPARE(sbLevel->value(), 149);
    QCOMPARE(pbPower->text(), power);
    pbTemp->click();
    pbLink->click();
    QVERIFY(!pbOnce->isEnabled());
    QCOMPARE(lblTemp->text(), QString("—"));
    teLog->clear();
    pbLink->click();
    QTRY_VERIFY(lblTemp->text().contains("."));
    QCOMPARE(teLog->toPlainText().count("发送"), 4);
    pbLight->click();
    QTRY_VERIFY(pbRead->isEnabled());
    QVERIFY(teLog->toPlainText().contains("03 01 00 80 50"));
    pbTemp->click();
    panel.findChild<QPushButton *>("pbFull")->click();
    QTRY_VERIFY(pbRead->isEnabled());
    QVERIFY(!pbTemp->isVisible());
    QVERIFY(!lblTemp->isVisible());
}

void ControlPanelTest::onDiagnostics()
{
    ControlPanel panel;
    auto *pbDiag = panel.findChild<QPushButton *>("pbDiagnostics");
    auto *pbOnce = panel.findChild<QPushButton *>("pbDiagnose");
    auto *pbTemp = panel.findChild<QPushButton *>("pbMonitoring");
    auto *pbLight = panel.findChild<QPushButton *>("pbLighting");
    auto *pbLink = panel.findChild<QPushButton *>("pbConnect");
    auto *pbRead = panel.findChild<QPushButton *>("pbRead");
    auto *lblBus = panel.findChild<QLabel *>("lblValueP31");
    auto *lblRaw = panel.findChild<QLabel *>("lblDetailP31");
    auto *lblOut = panel.findChild<QLabel *>("lblValueP32");
    auto *lblAlarm = panel.findChild<QLabel *>("lblValueP0C");
    auto *lblCount = panel.findChild<QLabel *>("lblDiagCount");
    auto *saBody = panel.findChild<QScrollArea *>();
    auto *teLog = panel.findChild<QTextEdit *>();

    panel.setAttribute(Qt::WA_DontShowOnScreen);
    panel.resize(1366, 768);
    panel.show();
    QTRY_VERIFY(pbRead->isEnabled());
    QVERIFY(!pbDiag->isVisible());
    panel.findChild<QPushButton *>("pbFive")->click();
    QTRY_VERIFY(pbDiag->isEnabled());
    teLog->clear();
    pbDiag->click();
    QVERIFY(!pbRead->isVisible() && !pbRead->isEnabled());
    QVERIFY(pbOnce->isVisible() && pbOnce->isEnabled());
    QVERIFY(teLog->toPlainText().isEmpty());
    pbOnce->click();
    QVERIFY(!pbOnce->isEnabled() && !pbLight->isEnabled());
    QTRY_VERIFY(pbOnce->isEnabled());
    QCOMPARE(lblBus->text(), QString("24.44 V"));
    QCOMPARE(lblRaw->text(), QString("原始值 2444  ·  0x098C"));
    QVERIFY(teLog->toPlainText().contains("输入电压 P31 · 2444"));
    QCOMPARE(lblOut->text(), QString("5.580 V"));
    QCOMPARE(lblAlarm->text(), QString("0x00"));
    QCOMPARE(lblCount->text(), QString("11 / 11 项"));
    QCOMPARE(teLog->toPlainText().count("发送"), 11);
    QCOMPARE(saBody->horizontalScrollBar()->maximum(), 0);
    QCOMPARE(saBody->verticalScrollBar()->maximum(), 0);
    if(qEnvironmentVariableIsSet("ASMADE_CAPTURE")){
        QVERIFY(panel.grab().save("diagnostics.png"));
    }
    pbTemp->click();
    QTRY_VERIFY(panel.findChild<QPushButton *>("pbSample")->isEnabled());
    QCOMPARE(lblBus->text(), QString("—"));
    QVERIFY(lblRaw->text().isEmpty());
    pbDiag->click();
    teLog->clear();
    QTest::qWait(1100);
    QVERIFY(teLog->toPlainText().isEmpty());
    pbOnce->click();
    pbLink->click();
    QVERIFY(!pbOnce->isEnabled());
    QCOMPARE(lblAlarm->text(), QString("—"));
    teLog->clear();
    pbLink->click();
    QVERIFY(pbOnce->isEnabled());
    QCOMPARE(teLog->toPlainText().count("发送"), 0);
    pbOnce->click();
    QTRY_VERIFY(pbOnce->isEnabled());
    QCOMPARE(teLog->toPlainText().count("发送"), 11);
    pbLight->click();
    QTRY_VERIFY(pbRead->isEnabled());
    QCOMPARE(teLog->toPlainText().count("发送"), 20);
    pbDiag->click();
    panel.findChild<QPushButton *>("pbFull")->click();
    QTRY_VERIFY(pbRead->isEnabled());
    QVERIFY(!pbDiag->isVisible() && !pbOnce->isVisible());
}

void ControlPanelTest::onStatusMonitor()
{
    ControlPanel panel;
    auto *pbStatus = panel.findChild<QPushButton *>("pbStatus");
    auto *pbPause = panel.findChild<QPushButton *>("pbStatusPause");
    auto *pbRead = panel.findChild<QPushButton *>("pbStatusRead");
    auto *pbLink = panel.findChild<QPushButton *>("pbConnect");
    auto *cbDemo = panel.findChild<QComboBox *>("cbStatusScenario");
    auto *lblEvent = panel.findChild<QLabel *>("lblStatusEvent");
    auto *lblVoltage = panel.findChild<QLabel *>("lblVoltageP17");
    auto *lblWord = panel.findChild<QLabel *>("lblValueP17");
    auto *twList = panel.findChild<QTableWidget *>("twStatusHistory");
    auto *teLog = panel.findChild<QTextEdit *>();
    auto *saBody = panel.findChild<QScrollArea *>();

    panel.setAttribute(Qt::WA_DontShowOnScreen);
    panel.resize(1366, 768);
    panel.show();
    QTRY_VERIFY(pbStatus->isEnabled());
    teLog->clear();
    pbStatus->click();
    QTRY_VERIFY(pbRead->isEnabled());
    QVERIFY(pbRead->isVisible() && cbDemo->isVisible());
    QCOMPARE(lblEvent->text(), QString("模拟  ·  无报警"));
    QCOMPARE(lblVoltage->text(), QString("24.00 V"));
    QCOMPARE(twList->item(0, 2)->text(), lblVoltage->text());
    QCOMPARE(twList->rowCount(), 1);
    QVERIFY(teLog->toPlainText().contains("03 17 00 8E 30"));
    QTRY_VERIFY(teLog->toPlainText().count("发送") >= 2);
    QTRY_VERIFY(pbRead->isEnabled());
    QCOMPARE(twList->rowCount(), 1);
    if(qEnvironmentVariableIsSet("ASMADE_CAPTURE")){
        QVERIFY(panel.grab().save("status-voltage.png"));
    }
    cbDemo->setCurrentIndex(1);
    emit cbDemo->activated(1);
    QTRY_VERIFY(lblEvent->text().contains("欠压报警"));
    QVERIFY(lblWord->text().contains("0x001"));
    QCOMPARE(lblVoltage->text(), QString("—"));
    QCOMPARE(twList->item(0, 2)->text(), lblVoltage->text());
    QCOMPARE(twList->item(0, 4)->text(), QString("11, 9, 8, 6, 0"));
    QCOMPARE(saBody->horizontalScrollBar()->maximum(), 0);
    QCOMPARE(saBody->verticalScrollBar()->maximum(), 0);
    if(qEnvironmentVariableIsSet("ASMADE_CAPTURE")){
        QVERIFY(panel.grab().save("status-demo.png"));
    }
    cbDemo->setCurrentIndex(2);
    emit cbDemo->activated(2);
    QTRY_VERIFY(lblEvent->text().contains("过压报警"));
    cbDemo->setCurrentIndex(3);
    emit cbDemo->activated(3);
    QTRY_VERIFY(lblEvent->text().contains("过电流报警"));
    cbDemo->setCurrentIndex(0);
    emit cbDemo->activated(0);
    QTRY_VERIFY(lblEvent->text().contains("无报警"));
    QCOMPARE(lblVoltage->text(), QString("24.00 V"));
    QCOMPARE(twList->rowCount(), 5);
    QVERIFY(!teLog->toPlainText().contains("写入"));
    pbPause->click();
    teLog->clear();
    QTest::qWait(1150);
    QVERIFY(teLog->toPlainText().isEmpty());
    pbRead->click();
    QTRY_VERIFY(pbRead->isEnabled());
    QCOMPARE(teLog->toPlainText().count("发送"), 1);
    pbPause->click();
    pbLink->click();
    QVERIFY(!pbRead->isEnabled() && !cbDemo->isEnabled());
    QCOMPARE(twList->rowCount(), 0);
    QVERIFY(!lblWord->text().contains("0x"));
    QCOMPARE(lblVoltage->text(), QString("—"));
    teLog->clear();
    pbLink->click();
    QTRY_VERIFY(pbRead->isEnabled());
    QCOMPARE(teLog->toPlainText().count("发送"), 1);
    panel.findChild<QPushButton *>("pbLighting")->click();
    QTRY_VERIFY(panel.findChild<QPushButton *>("pbRead")->isEnabled());
    teLog->clear();
    QTest::qWait(1150);
    QVERIFY(teLog->toPlainText().isEmpty());
    panel.findChild<QPushButton *>("pbFive")->click();
    QVERIFY(!pbStatus->isVisible() && !pbRead->isVisible());
}

void ControlPanelTest::onStatusVoltage()
{
    StatusMonitor view(nullptr);
    auto *lblVoltage = view.findChild<QLabel *>("lblVoltageP17");
    auto *lblWord = view.findChild<QLabel *>("lblValueP17");
    auto *twList = view.findChild<QTableWidget *>("twStatusHistory");
    QSignalSpy events(&view, &StatusMonitor::sigEvent);

    view.reset(false, true);
    QCOMPARE(lblVoltage->text(), QString("—"));
    view.onReading(2839);
    QCOMPARE(lblVoltage->text(), QString("23.66 V"));
    view.onReading(1685);
    QCOMPARE(lblVoltage->text(), QString("14.04 V"));
    QCOMPARE(twList->item(0, 4)->text(), QString("11, 10, 8, 7, 1"));
    view.onReading(2895);
    QCOMPARE(lblVoltage->text(), QString("24.13 V"));
    view.onReading(1798);
    QCOMPARE(lblVoltage->text(), QString("14.98 V"));
    QVERIFY(lblWord->text().contains("0x706  /  1798"));
    QCOMPARE(twList->item(0, 2)->text(), lblVoltage->text());
    QCOMPARE(twList->item(0, 3)->text(), QString("0x706"));
    view.onReading(0);
    QCOMPARE(lblVoltage->text(), QString("0.00 V"));
    view.onReading(4095);
    QCOMPARE(lblVoltage->text(), QString("34.13 V"));
    QCOMPARE(events.size(), 1);
    QVERIFY(!events.last().at(1).toBool());
    view.onReading(-1);
    QCOMPARE(lblVoltage->text(), QString("—"));
    QVERIFY(events.last().at(1).toBool());
    view.onReading(2900);
    QCOMPARE(lblVoltage->text(), QString("24.17 V"));
    QVERIFY(!events.last().at(1).toBool());
}

void ControlPanelTest::onStatusCodes()
{
    StatusMonitor view(nullptr);
    auto *pbCodes = view.findChild<QPushButton *>("pbStatusCodes");
    auto *cbDemo = view.findChild<QComboBox *>("cbStatusScenario");
    auto *lblEvent = view.findChild<QLabel *>("lblStatusEvent");
    auto *lblWord = view.findChild<QLabel *>("lblValueP17");
    auto *twList = view.findChild<QTableWidget *>("twStatusHistory");
    auto *lblVoltage = view.findChild<QLabel *>("lblVoltageP17");
    QSignalSpy events(&view, &StatusMonitor::sigEvent);

    view.reset(false, true);
    QVERIFY(cbDemo->isHidden());
    view.onReading(-1);
    QCOMPARE(lblEvent->text(), QString("读取失败"));
    view.onReading(0);
    QCOMPARE(lblEvent->text(), QString("报警状态未知"));
    auto *lblHint = view.findChild<QLabel *>("lblStatusDetail");

    QVERIFY(lblHint->text().contains("未设电压报警阈值"));
    view.onReading(1);
    QCOMPARE(lblEvent->text(), QString("报警状态未知"));
    view.onReading(1);
    QCOMPARE(twList->rowCount(), 3);
    QTimer::singleShot(0, &view, [](){
        auto *dlg = QApplication::activeModalWidget();
        auto *sbLow = dlg->findChild<QSpinBox *>("sbAlarm0");
        auto *sbHigh = dlg->findChild<QSpinBox *>("sbAlarm1");
        auto *box = dlg->findChild<QDialogButtonBox *>();
        auto *pbApply = box->button(QDialogButtonBox::Ok);

        sbLow->setValue(25);
        sbHigh->setValue(25);
        pbApply->click();
        QVERIFY(dlg->isVisible());
        sbHigh->setValue(0xA55);
        pbApply->click();
    });
    pbCodes->click();
    view.onReading(25);
    QCOMPARE(lblEvent->text(), QString("母线欠压报警"));
    QCOMPARE(lblVoltage->text(), QString("—"));
    QVERIFY(events.last().at(1).toBool());
    view.onReading(0xA55);
    QCOMPARE(lblEvent->text(), QString("母线过压报警"));
    view.onReading(-1);
    QCOMPARE(lblEvent->text(), QString("读取失败"));
    QVERIFY(!lblWord->text().contains("0x"));
    view.onReading(0xA55);
    QCOMPARE(lblEvent->text(), QString("母线过压报警"));
    view.onReading(0xA54);
    QCOMPARE(lblEvent->text(), QString("报警状态未知"));
    QVERIFY(lblHint->text().contains("2 个完整码"));
    QVERIFY(!events.last().at(1).toBool());
    QCOMPARE(lblVoltage->text(), QString("22.03 V"));
    for(int32_t i = 1; i <= 55; ++i){
        view.onReading(i);
    }
    QCOMPARE(twList->rowCount(), 50);
    view.reset(false, false);
    view.onReading(25);
    QCOMPARE(twList->rowCount(), 0);
    view.reset(false, true);
    view.onReading(25);
    QCOMPARE(lblEvent->text(), QString("报警状态未知"));
    QCOMPARE(lblVoltage->text(), QString("0.21 V"));
}

void ControlPanelTest::onBusVoltage()
{
    DiagnosticView view(nullptr);
    auto *lblBus = view.findChild<QLabel *>("lblValueP31");
    auto *lblRaw = view.findChild<QLabel *>("lblDetailP31");

    view.onReading(0x31, 2044);
    QCOMPARE(lblBus->text(), QString("20.44 V"));
    QCOMPARE(lblRaw->text(), QString("原始值 2044  ·  0x07FC"));
    view.onReading(0x31, 2040);
    QCOMPARE(lblBus->text(), QString("20.40 V"));
    view.onReading(0x31, 0);
    QCOMPARE(lblBus->text(), QString("0.00 V"));
    QCOMPARE(lblRaw->text(), QString("原始值 0  ·  0x0000"));
    view.onReading(0x31, 65535);
    QCOMPARE(lblBus->text(), QString("655.35 V"));
    QCOMPARE(lblRaw->text(), QString("原始值 65535  ·  0xFFFF"));
    view.onReading(0x31, -1);
    QCOMPARE(lblBus->text(), QString("—"));
    QCOMPARE(lblRaw->text(), QString("读取失败"));
}

void ControlPanelTest::onDiagnosticErrors()
{
    DiagnosticView view(nullptr);
    auto *lblLevel = view.findChild<QLabel *>("lblValueP21");
    auto *lblCode = view.findChild<QLabel *>("lblDetailP0C");

    view.onReading(0x32, 5730);
    QCOMPARE(view.findChild<QLabel *>("lblValueP32")->text(),
             QString("5.730 V"));
    QCOMPARE(view.findChild<QLabel *>("lblDetailP32")->text(),
             QString("5730 mV"));
    view.onReading(0x21, 255);
    QCOMPARE(lblLevel->text(), QString("255"));
    QCOMPARE(view.findChild<QLabel *>("lblDetailP21")->text(),
             QString("0xFF"));
    view.onReading(0x0C, 16);
    QVERIFY(lblCode->text().contains("超出协议范围"));
    view.onReading(0x21, -1);
    QCOMPARE(lblLevel->text(), QString("—"));
    QCOMPARE(view.findChild<QLabel *>("lblDetailP21")->text(),
             QString("读取失败"));
    view.clear();
    QVERIFY(lblCode->text().isEmpty());
}

void ControlPanelTest::onRawValues()
{
    TemperatureView view(nullptr);

    view.append({2221, 1200, -1, 0}, 1000);
    QCOMPARE(view.findChild<QLabel *>("lblTemp1")->text(), QString("2221"));
    QCOMPARE(view.findChild<QLabel *>("lblTemp2")->text(), QString("120.0"));
    QCOMPARE(view.findChild<QLabel *>("lblTemp3")->text(), QString("—"));
    QCOMPARE(view.findChild<QLabel *>("lblTemp4")->text(), QString("0.0"));
}

void ControlPanelTest::onOpenSensors()
{
    TemperatureView view(nullptr);
    auto *lblUnit2 = view.findChild<QLabel *>("lblUnit2");
    auto *lblUnit3 = view.findChild<QLabel *>("lblUnit3");
    auto *pbCard = view.findChild<QPushButton *>("pbSensor2");
    auto summary = view.append({7, 2205, 2204, 608}, 1000);

    QCOMPARE(summary.missing, 0);
    QVERIFY(summary.isChecking && !summary.hasOutlier);
    QCOMPARE(lblUnit2->text(), QString("检测中"));
    summary = view.append({6, 2203, 2200, 607}, 1000);
    QCOMPARE(summary.missing, 2);
    QVERIFY(!summary.isChecking && !summary.hasOutlier);
    QCOMPARE(lblUnit2->text(), QString("未接入传感器"));
    QCOMPARE(lblUnit3->text(), QString("未接入传感器"));
    QVERIFY(pbCard->toolTip().contains("2203"));
    QCOMPARE(view.findChild<QLabel *>("lblTemp1")->text(), QString("0.6"));
    QCOMPARE(view.findChild<QLabel *>("lblTemp2")->text(), QString("—"));
    QCOMPARE(view.findChild<QLabel *>("lblTemp4")->text(), QString("60.7"));
    QVERIFY(view.findChild<QLabel *>("lblScale")->text().endsWith("°C"));
    summary = view.append({2180, 254, -1, 2220}, 1000);
    QCOMPARE(lblUnit2->text(), QString("°C"));
    QCOMPARE(lblUnit3->text(), QString("读取失败"));
    QCOMPARE(summary.missing, 0);
    summary = view.append({2220, 2179, 2200, 2180}, 1000);
    QCOMPARE(summary.missing, 2);
    QVERIFY(summary.hasOutlier && summary.isChecking);
    QCOMPARE(lblUnit2->text(), QString("原始值"));
    QCOMPARE(lblUnit3->text(), QString("检测中"));
    view.reset();
    summary = view.append({2200, 2200, 2200, 2200}, 1000);
    QCOMPARE(summary.missing, 0);
    summary = view.append({2200, 2200, 2200, 2200}, 1000);
    QCOMPARE(summary.missing, 4);
}

QTEST_MAIN(ControlPanelTest)
#include "controlpaneltest.moc"
