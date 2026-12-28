/**
 * @file src/diagnosticview.h
 * @brief 功能：声明 5V 诊断读数面板。
 * @author Codex
 * @date 2026-12-28
 * CopyRight (C) Asmade
 */

#ifndef DIAGNOSTICVIEW_H
#define DIAGNOSTICVIEW_H

#include <QHash>
#include <QWidget>
#include <stdint.h>

class QLabel;

class DiagnosticView : public QWidget
{
    Q_OBJECT

public:
    explicit DiagnosticView(QWidget *parent);
    int32_t count() const;
    void clear();

public slots:
    void onReading(int address, int value);

private:
    struct Reading_t{
        QLabel *lblValue;
        QLabel *lblDetail;
    };

    QWidget *createCard(const int32_t &address, const QString &title);
    QHash<int32_t, Reading_t> m_readings;
};

#endif
