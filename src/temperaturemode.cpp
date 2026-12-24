/**
 * @file src/temperaturemode.cpp
 * @brief 功能：管理 5V 温度模式的采样周期、切换和异常提示。
 * @author Codex
 * @date 2026-12-24
 * CopyRight (C) Asmade
 */

#include "controlpanel.h"

#include <QLabel>
#include <QPushButton>
#include <QTime>

using namespace LightboardProtocol;

void ControlPanel::showTemperature(const bool &isActive)
{
    if(isActive==m_isMonitoring || !m_isFiveVolt){
        updateControls();
        return;
    }
    m_isMonitoring = isActive;
    if(m_isMonitoring){
        startSampling();
    }else{
        stopSampling();
        if(m_isConnected && m_unknown==(1<<SWITCH_ADDRESS)-1){
            m_session.readAll();
        }
        if(m_isConnected && !m_session.isBusy()){
            const bool hasError = (m_unknown != 0);

            showStatus(hasError ? "请重新读取全部" : "已返回调光", hasError);
        }
    }
    updateControls();
}

void ControlPanel::startSampling()
{
    if(!m_isConnected || !m_isFiveVolt || !m_isMonitoring){
        return;
    }
    m_isPaused = false;
    m_lblSampling->setText("●  采集中");
    m_lblSampling->setStyleSheet("color:#19805c");
    m_pbPause->setText("暂停采集");
    onTrace("系统", "开始采集 5V 温度寄存器 0x11～0x14");
    showStatus("等待读数", false);
    m_poll.start();
    onSample();
}

void ControlPanel::stopSampling()
{
    m_poll.stop();
    m_session.cancelTemperatures();
    m_isPaused = false;
    m_isSampling = false;
    m_wigTemperature->reset();
    m_lblSampling->setText("未采集");
    m_lblSampling->setStyleSheet("color:#607489");
    m_lblLast->setText("--:--:--");
    m_pbPause->setText("暂停采集");
}

/*
 * 一个周期内只允许一轮在途请求。暂停时也允许用户手动读取。
 * 无返回值。
 */
void ControlPanel::onSample()
{
    if(!m_isMonitoring || !m_isConnected || m_session.isBusy()){
        return;
    }
    m_readings.fill(-1);
    m_isSampling = true;
    m_session.readTemperatures();
}

/*
 * 等待四路均返回或超时，确保未响应的通道不沿用上轮读数。
 * @errors：本轮未通过协议校验或超时的通道。
 * 无返回值。
 */
void ControlPanel::finishSample(const QStringList &errors)
{
    m_isSampling = false;
    m_lblLast->setText(QTime::currentTime().toString("HH:mm:ss"));

    const auto summary = m_wigTemperature->append(m_readings,
                                                  m_poll.interval());

    if(!errors.isEmpty()){
        showStatus(QString("%1 路读取失败，请查看日志").arg(errors.size()),
                   true);
    }else if(summary.hasOutlier){
        showStatus("读数超出协议范围，请核对换算方式", true);
    }else if(summary.isChecking){
        showStatus("正在确认传感器接入状态", false);
    }else if(summary.missing > 0){
        showStatus(QString("%1 路未接入传感器").arg(summary.missing), false);
    }else{
        showStatus(m_isSimulated ? "模拟温度" : "按协议换算 · 0.1 °C", false);
    }
}
