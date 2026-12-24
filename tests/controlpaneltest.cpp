/**
 * @file tests/controlpaneltest.cpp
 * @brief 功能：通过桌面控件验证模拟调光、保存与断开行为。
 * @author Codex
 * @date 2026-12-24
 * CopyRight (C) Asmade
 */

#include "controlpanel.h"

#include <QtTest>
#include <QAction>
#include <QComboBox>
#include <QDialog>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSerialPort>
#include <QSlider>
#include <QSpinBox>
#include <QTextEdit>

class ControlPanelTest : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void onControls();
    void onModeChange();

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

QTEST_MAIN(ControlPanelTest)
#include "controlpaneltest.moc"
