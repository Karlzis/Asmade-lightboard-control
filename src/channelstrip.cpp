/**
 * @file src/channelstrip.cpp
 * @brief 功能：绘制亮度刻度并区分拖动预览、提交和设备确认。
 * @author Codex
 * @date 2026-12-24
 * CopyRight (C) Asmade
 */

#include "channelstrip.h"
#include "lightboardprotocol.h"

#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QStyle>
#include <QVBoxLayout>

using namespace LightboardProtocol;

namespace{

class LevelSlider : public QSlider
{
public:
    explicit LevelSlider(QWidget *parent)
        : QSlider(Qt::Vertical, parent)
    {
        setRange(0, MAX_BRIGHTNESS);
        setMinimumSize(72, 120);
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::StrongFocus);
    }

protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    enum Layout_e{
        MARGIN = 13,
        TICKS = 16
    };

    void moveTo(const int32_t &y);
};

void LevelSlider::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    const int32_t x    = width() / 2 + 14;
    const int32_t span = height() - 2 * MARGIN;
    const int32_t y    = MARGIN + QStyle::sliderPositionFromValue(
        minimum(), maximum(), value(), span, true);
    const bool isOn = property("lit").toBool();
    auto font       = painter.font();

    painter.setRenderHint(QPainter::Antialiasing);
    font.setPixelSize(11);
    painter.setFont(font);
    for(int32_t i = 0; i <= TICKS; ++i){
        const int32_t tick = MARGIN + qRound(span * i / double(TICKS));
        const bool isMajor = (i % (TICKS / 2) == 0);

        painter.setPen(QColor("#bcc9d8"));
        painter.drawLine(x - (isMajor ? 24 : 20), tick, x - 15, tick);
        if(isMajor){
            const auto text = i == 0 ? "255" : (i == TICKS ? "0" : "128");

            painter.setPen(QColor("#718299"));
            painter.drawText(0, tick - 9, x - 28, 18,
                             Qt::AlignRight | Qt::AlignVCenter, text);
        }
    }
    painter.setPen(QPen(QColor("#e7ebf0"), 10, Qt::SolidLine, Qt::RoundCap));
    painter.drawLine(x, MARGIN, x, height() - MARGIN);

    const QColor fill(isOn ? "#e98e52" : "#c3ccd6");

    painter.setPen(QPen(fill, 10, Qt::SolidLine, Qt::RoundCap));
    painter.drawLine(x, y, x, height() - MARGIN);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(34, 48, 68, 22));
    painter.drawRoundedRect(x - 18, y - 9, 36, 23, 6, 6);
    painter.setPen(QColor(hasFocus() ? "#d67537" : "#c9d3df"));
    painter.setBrush(Qt::white);
    painter.drawRoundedRect(x - 17, y - 10, 34, 20, 5, 5);
    painter.setPen(QColor("#9aabbe"));
    painter.drawLine(x - 7, y - 1, x + 7, y - 1);
    painter.drawLine(x - 7, y + 2, x + 7, y + 2);
}

void LevelSlider::moveTo(const int32_t &y)
{
    setValue(QStyle::sliderValueFromPosition(minimum(), maximum(),
             y - MARGIN, height() - 2 * MARGIN, true));
}

void LevelSlider::mousePressEvent(QMouseEvent *event)
{
    if(event->button() == Qt::LeftButton){
        setSliderDown(true);
        moveTo(event->y());
    }
}

void LevelSlider::mouseMoveEvent(QMouseEvent *event)
{
    if(isSliderDown()){
        moveTo(event->y());
    }
}

void LevelSlider::mouseReleaseEvent(QMouseEvent *event)
{
    if(event->button()==Qt::LeftButton && isSliderDown()){
        moveTo(event->y());
        setSliderDown(false);
    }
}

QIcon switchIcon(const bool &isOn)
{
    QPixmap image(38, 22);

    image.fill(Qt::transparent);

    QPainter painter(&image);

    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(isOn ? "#d67537" : "#c2cbd6"));
    painter.drawRoundedRect(0, 0, 38, 22, 11, 11);
    painter.setBrush(Qt::white);
    painter.drawEllipse(isOn ? 19 : 3, 3, 16, 16);
    return QIcon(image);
}

QPixmap bulb(const bool &isOn)
{
    QPixmap image(20, 24);

    image.fill(Qt::transparent);

    QPainter painter(&image);

    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(QColor(isOn ? "#da7130" : "#8b9bb0"), 1.5));
    painter.setBrush(QColor(isOn ? "#ffe1c6" : "#f3f5f7"));
    painter.drawEllipse(4, 3, 12, 13);
    painter.drawLine(7, 18, 13, 18);
    painter.drawLine(9, 21, 11, 21);
    return image;
}

}

ChannelStrip::ChannelStrip(const int32_t &channel, QWidget *parent)
    : QWidget(parent)
{
    auto *layout  = new QVBoxLayout(this);
    auto *title   = new QHBoxLayout;
    auto *editor  = new QHBoxLayout;
    auto *lblText = new QLabel(QString("CH%1").arg(channel), this);
    auto *pbMinus = new QPushButton("−", this);
    auto *pbPlus  = new QPushButton("+", this);

    setObjectName(QString("ch%1").arg(channel));
    layout->setContentsMargins(6, 0, 6, 0);
    layout->setSpacing(7);
    m_lblName    = new QLabel(this);
    m_lblPercent = new QLabel(this);
    m_sldLevel   = new LevelSlider(this);
    m_sbLevel    = new QSpinBox(this);
    m_pbPower    = new QPushButton(this);
    lblText->setStyleSheet("font: 600 16px 'Segoe UI'");
    title->setSpacing(5);
    title->addStretch();
    title->addWidget(m_lblName);
    title->addWidget(lblText);
    title->addStretch();
    layout->addLayout(title);
    m_lblPercent->setObjectName("lblPercent");
    m_lblPercent->setAlignment(Qt::AlignCenter);
    m_lblPercent->setFixedHeight(40);
    layout->addWidget(m_lblPercent);
    m_sldLevel->setAccessibleName(lblText->text() + " 亮度");
    layout->addWidget(m_sldLevel, 1);
    editor->setSpacing(0);
    m_sbLevel->setRange(0, MAX_BRIGHTNESS);
    m_sbLevel->setAlignment(Qt::AlignCenter);
    m_sbLevel->setKeyboardTracking(false);
    m_sbLevel->setButtonSymbols(QSpinBox::NoButtons);
    m_sbLevel->setObjectName("sbLevel");
    m_sbLevel->setAccessibleName(lblText->text() + " 设定值");
    m_sbLevel->setMinimumWidth(36);
    m_sbLevel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    pbMinus->setObjectName("pbMinus");
    pbPlus->setObjectName("pbPlus");
    pbMinus->setFixedWidth(26);
    pbPlus->setFixedWidth(26);
    editor->addWidget(pbMinus);
    editor->addWidget(m_sbLevel, 1);
    editor->addWidget(pbPlus);
    layout->addLayout(editor);
    m_pbPower->setObjectName("pbPower");
    m_pbPower->setIconSize(QSize(38, 22));
    layout->addWidget(m_pbPower);

    connect(pbMinus, &QPushButton::clicked, m_sbLevel, &QSpinBox::stepDown);
    connect(pbPlus, &QPushButton::clicked, m_sbLevel, &QSpinBox::stepUp);
    connect(m_pbPower, &QPushButton::clicked, this, [this](){
        emit sigPower(m_power == 0);
    });
    connect(m_sbLevel, qOverload<int>(&QSpinBox::valueChanged),
            m_sldLevel, &QSlider::setValue);
    connect(m_sldLevel, &QSlider::valueChanged, this, [this](int value){
        preview(value);
        if(!m_sldLevel->isSliderDown()){
            submit();
        }
    });
    connect(m_sldLevel, &QSlider::sliderReleased, this, [this](){
        submit();
    });
    reset(true);
}

void ChannelStrip::reset(const bool &canSwitch)
{
    m_canSwitch = canSwitch;
    m_power = -1;
    m_level = -1;
    preview(0);
    updateAppearance();
}

void ChannelStrip::submit()
{
    if(m_level != m_sldLevel->value()){
        emit sigLevel(m_sldLevel->value());
    }
}

void ChannelStrip::preview(const int32_t &value)
{
    const QSignalBlocker sliderBlock(m_sldLevel);
    const QSignalBlocker spinBlock(m_sbLevel);
    const int32_t percent = qRound(value * 100.0 / MAX_BRIGHTNESS);

    m_sldLevel->setValue(value);
    m_sbLevel->setValue(value);
    m_lblPercent->setText(QString("<b style='font-size:26px'>%1</b> %")
                          .arg(percent));
}

void ChannelStrip::setLevel(const int32_t &level)
{
    m_level = level;
    if(m_level >= 0){
        preview(m_level);
    }
    updateAppearance();
}

void ChannelStrip::setPower(const int32_t &power)
{
    m_power = power;
    updateAppearance();
}

void ChannelStrip::updateAppearance()
{
    const bool isOn = (!m_canSwitch || m_power==1);

    m_sldLevel->setProperty("lit", isOn);
    m_sldLevel->update();
    m_lblName->setPixmap(bulb(isOn && m_level>0));
    m_pbPower->setEnabled(m_canSwitch && m_power>=0);
    m_pbPower->setIcon(m_canSwitch && m_power>=0 ? switchIcon(isOn)
                                                : QIcon());
    if(!m_canSwitch){
        m_pbPower->setText("仅调光");
    }else if(m_power < 0){
        m_pbPower->setText("开关未知");
    }else{
        m_pbPower->setText(isOn ? " 开启" : " 关闭");
    }
    if(m_level < 0){
        m_lblPercent->setText("未确认");
        m_lblPercent->setStyleSheet("color:#b04423");
    }else{
        m_lblPercent->setStyleSheet(isOn ? "color:#252c36" : "color:#8997aa");
    }
}
