//
// AirPodsDesktop - AirPods Desktop User Experience Enhancement Program.
// Copyright (C) 2021-2022 SpriteOvO
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program.  If not, see <https://www.gnu.org/licenses/>.
//

#include "ControlCenter.h"

#include <algorithm>
#include <cmath>

#include <QAbstractButton>
#include <QAction>
#include <QEvent>
#include <QFrame>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QPainter>
#include <QPainterPath>
#include <QPainterPathStroker>
#include <QScreen>
#include <QTextLayout>
#include <QVariantAnimation>
#include <QVBoxLayout>

#include "../Core/Settings.h"
#include "AapStatus.h"
#include "SettingsUi.h"
#include "Theme.h"
#include "TrayMenu.h"

namespace Gui {

using SettingsUi::Fluent;
using SettingsUi::PaintSvg;

namespace {

constexpr int kShadow = 16;    // transparent room around the surface for its shadow
constexpr int kWidth = 360;    // the surface
constexpr int kPadding = 14;   // inside the surface
constexpr int kGap = 10;       // between cards
constexpr int kScreenGap = 12; // between the surface and the screen's edge
constexpr qreal kRadius = 12;  // the surface's corners
constexpr qreal kCardRadius = 10;
constexpr int kRing = 76; // a battery ring's box
constexpr qreal kRingRadius = 32;
constexpr qreal kRingWidth = 6;
constexpr int kDisc = 48; // a round toggle

QFont Sized(const QFont &base, qreal pixels, int weight = -1)
{
    QFont font = base;
    font.setPixelSize(qRound(pixels));
    if (weight > 0) {
        font.setWeight(static_cast<QFont::Weight>(weight));
    }
    return font;
}

// A line of text in `font`, fallback fonts included: CJK glyphs come from a taller font.
qreal LineHeight(const QFont &font)
{
    QTextLayout layout{QStringLiteral("Ag國あ"), font};
    layout.beginLayout();
    QTextLine line = layout.createLine();
    layout.endLayout();
    return std::max(QFontMetricsF{font}.height(), line.isValid() ? line.height() : 0.0);
}

QColor WithAlpha(QColor color, qreal alpha)
{
    color.setAlphaF(alpha);
    return color;
}

// The round toggles' off fills, which the settings window has no use for.
struct DiscColors {
    QColor off, offHover, offPressed;
};

DiscColors Discs(bool dark)
{
    return dark ? DiscColors{QColor{"#3A3A3A"}, QColor{"#454545"}, QColor{"#4A4A4A"}}
                : DiscColors{QColor{"#E6E6E6"}, QColor{"#DCDCDC"}, QColor{"#D4D4D4"}};
}

// clang-format off
// The parts inside the battery rings, drawn, never Apple's pictures (DESIGN.md). Each one's
// bounding box is centred on the ring's centre, (38, 38) in a 76 x 76 box.
constexpr auto kLeftPod = R"(<rect x="30.5" y="32.75" width="6" height="21" rx="3" fill="@fill" stroke="none"/><circle cx="38" cy="30.25" r="8" fill="@fill" stroke="none"/>)";
constexpr auto kRightPod = R"(<rect x="39.5" y="32.75" width="6" height="21" rx="3" fill="@fill" stroke="none"/><circle cx="38" cy="30.25" r="8" fill="@fill" stroke="none"/>)";
constexpr auto kCase = R"(<rect x="23" y="25.5" width="30" height="25" rx="9.5" fill="@fill" stroke="none"/><path d="M23.8 34h28.4" stroke="@line" stroke-width="1.6"/>)";
constexpr auto kHeadphones = R"(<path d="M24 43v-6a14 14 0 0 1 28 0v6" stroke-width="3"/><rect x="21" y="40" width="8" height="13" rx="3" fill="@fill" stroke="none"/><rect x="47" y="40" width="8" height="13" rx="3" fill="@fill" stroke="none"/>)";

constexpr auto kIconConversation = R"(<circle cx="7.5" cy="6.5" r="2.6"/><path d="M2.5 16.5c0-3 2.2-5 5-5s5 2 5 5"/><path d="M13 3.5h4.5a1 1 0 0 1 1 1v3a1 1 0 0 1-1 1H16l-1.6 1.6V8.5H13a1 1 0 0 1-1-1v-3a1 1 0 0 1 1-1z"/>)";
constexpr auto kIconLatency = R"(<path d="M2 10h2.5l2-5 3 10 2.5-7 1.5 2H18"/>)";
constexpr auto kIconMore = R"(<circle cx="3.5" cy="8" r="1.2" fill="currentColor" stroke="none"/><circle cx="8" cy="8" r="1.2" fill="currentColor" stroke="none"/><circle cx="12.5" cy="8" r="1.2" fill="currentColor" stroke="none"/>)";
constexpr auto kIconDownload = R"(<path d="M8 2.5v7.5M4.8 7l3.2 3.2L11.2 7M3 13.2h10"/>)";
constexpr auto kIconQuit = R"(<path d="M8 2v5.5"/><path d="M4.7 4.3a5 5 0 1 0 6.6 0"/>)";
// The header's theme switch shows where a click takes it: a moon in light mode, a sun in dark.
constexpr auto kIconMoon = R"(<path d="M13.5 9.6A5.8 5.8 0 0 1 6.4 2.5a5.8 5.8 0 1 0 7.1 7.1z"/>)";
constexpr auto kIconSun = R"(<circle cx="8" cy="8" r="3"/><path d="M8 1.5v1.3M8 13.2v1.3M1.5 8h1.3M13.2 8h1.3M3.4 3.4l.9.9M11.7 11.7l.9.9M3.4 12.6l.9-.9M11.7 4.3l.9-.9"/>)";
// clang-format on

} // namespace

namespace ControlCenterParts {

//
// A card: the Fluent card surface with a hairline border and 10px corners.
//
class Card : public QFrame
{
public:
    explicit Card(QWidget *parent) : QFrame{parent} {}

protected:
    void paintEvent(QPaintEvent *) override
    {
        const auto f = Fluent::Current();
        QPainter painter{this};
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(QPen{f.cardBorder, 1});
        painter.setBrush(f.card);
        painter.drawRoundedRect(
            QRectF{rect()}.adjusted(0.5, 0.5, -0.5, -0.5), kCardRadius, kCardRadius);
    }
};

//
// A flat button: an icon in a 32px square (theme, more) or an accent text link.
//
class FlatButton : public QAbstractButton
{
public:
    FlatButton(const char *icon, QWidget *parent) : QAbstractButton{parent}, _icon{icon}
    {
        setAttribute(Qt::WA_Hover);
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::TabFocus);
    }

    QSize sizeHint() const override
    {
        if (_icon != nullptr) {
            return {32, 32};
        }
        const QFont font = Sized(this->font(), 13);
        return QSize{
            static_cast<int>(std::ceil(QFontMetricsF{font}.horizontalAdvance(text()))) + 12, 32};
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        const auto f = Fluent::Current();
        QPainter painter{this};
        painter.setRenderHint(QPainter::Antialiasing);
        const bool hovered = underMouse() && isEnabled();
        if (isDown() || hovered) {
            painter.setPen(Qt::NoPen);
            painter.setBrush(QColor{127, 127, 127, isDown() ? 51 : (_icon != nullptr ? 36 : 31)});
            painter.drawRoundedRect(QRectF{rect()}, 6, 6);
        }
        if (_icon != nullptr) {
            PaintSvg(
                painter, QRectF{8, 8, 16, 16}, QString::fromUtf8(_icon), "0 0 16 16",
                hovered ? f.text : f.textSecondary, 1.3);
            return;
        }
        painter.setFont(Sized(font(), 13));
        painter.setPen(f.accent);
        painter.drawText(rect(), Qt::AlignCenter, text());
    }

public:
    void SetIcon(const char *icon)
    {
        _icon = icon;
        update();
    }

private:
    const char *_icon;
};

//
// The AirPods' name, how they are, and a switch between light and dark.
//
class Header : public QWidget
{
public:
    explicit Header(QWidget *parent) : QWidget{parent}, _theme{new FlatButton{kIconMoon, this}}
    {
        QSizePolicy policy{QSizePolicy::Preferred, QSizePolicy::Fixed};
        policy.setHeightForWidth(true);
        setSizePolicy(policy);
    }

    FlatButton *ThemeButton() const
    {
        return _theme;
    }

    void SetTexts(const QString &name, const QString &status, const QString &hint)
    {
        _name = name;
        _status = status;
        _hint = hint;
        updateGeometry();
        update();
    }

    bool hasHeightForWidth() const override
    {
        return true;
    }

    int heightForWidth(int width) const override
    {
        qreal height = 2 + LineHeight(NameFont()) + 1 + LineHeight(TextFont());
        if (!_hint.isEmpty()) {
            height += 1 + QFontMetricsF{TextFont()}
                              .boundingRect(
                                  QRectF{0, 0, TextWidth(width), 1000},
                                  Qt::AlignLeft | Qt::TextWordWrap, _hint)
                              .height();
        }
        return static_cast<int>(std::ceil(std::max<qreal>(height, 34)));
    }

    QSize sizeHint() const override
    {
        return {kWidth - 2 * kPadding, heightForWidth(kWidth - 2 * kPadding)};
    }

protected:
    void resizeEvent(QResizeEvent *) override
    {
        _theme->setGeometry(width() - 32, (height() - 32) / 2, 32, 32);
    }

    void paintEvent(QPaintEvent *) override
    {
        const auto f = Fluent::Current();
        QPainter painter{this};
        const qreal textWidth = TextWidth(width());
        qreal y = 2;

        const QFont name = NameFont();
        painter.setFont(name);
        painter.setPen(f.text);
        const qreal nameHeight = LineHeight(name);
        painter.drawText(
            QRectF{2, y, textWidth, nameHeight}, Qt::AlignLeft | Qt::AlignVCenter,
            QFontMetricsF{name}.elidedText(_name, Qt::ElideRight, textWidth));
        y += nameHeight + 1;

        const QFont text = TextFont();
        painter.setFont(text);
        painter.setPen(f.textSecondary);
        const qreal textHeight = LineHeight(text);
        painter.drawText(
            QRectF{2, y, textWidth, textHeight}, Qt::AlignLeft | Qt::AlignVCenter,
            QFontMetricsF{text}.elidedText(_status, Qt::ElideRight, textWidth));
        y += textHeight + 1;

        if (!_hint.isEmpty()) {
            painter.drawText(
                QRectF{2, y, textWidth, height() - y}, Qt::AlignLeft | Qt::TextWordWrap, _hint);
        }
    }

private:
    QFont NameFont() const
    {
        return Sized(font(), 15, QFont::DemiBold);
    }
    QFont TextFont() const
    {
        return Sized(font(), 12);
    }
    static qreal TextWidth(int width)
    {
        return std::max(40, width - 2 - 10 - 32);
    }

    FlatButton *_theme;
    QString _name, _status, _hint;
};

//
// Three battery rings, as the iPhone's battery widget: a drawn part inside, the level as a green
// arc (red when low), the percentage below. They fill from empty when the popup opens.
//
class BatteryCard : public Card
{
public:
    struct Ring {
        const char *glyph;
        std::optional<int> level; // none: unavailable
        bool charging{false};
        QString name; // for the accessible description
    };

    explicit BatteryCard(QWidget *parent)
        : Card{parent}, _fill{new QVariantAnimation{this}}, _sweep{new QVariantAnimation{this}}
    {
        _fill->setDuration(360);
        _fill->setEasingCurve(QEasingCurve::OutExpo);
        _fill->setStartValue(0.0);
        _fill->setEndValue(1.0);
        connect(_fill, &QVariantAnimation::valueChanged, this, [this](const QVariant &value) {
            _progress = value.toReal();
            update();
        });
        // A lighter green that runs round a charging ring once every 2.8 seconds.
        _sweep->setDuration(2800);
        _sweep->setStartValue(0.0);
        _sweep->setEndValue(360.0);
        _sweep->setLoopCount(-1);
        connect(_sweep, &QVariantAnimation::valueChanged, this, [this](const QVariant &value) {
            _sweepAngle = value.toReal();
            update();
        });
        setFixedHeight(
            16 + kRing + 6 + static_cast<int>(std::ceil(LineHeight(PercentFont()))) + 12);
    }

    void SetRings(std::vector<Ring> rings, const QString &low)
    {
        // Levels already on screen move to their new value; new rings start where they are.
        std::vector<qreal> from;
        bool moved = rings.size() != _rings.size();
        for (size_t i = 0; i < rings.size(); ++i) {
            from.push_back(i < _rings.size() ? Shown(i) : Target(rings[i]));
            moved = moved || i >= _rings.size() || Target(rings[i]) != Target(_rings[i]);
        }
        _rings = std::move(rings);
        _low = low;
        // Only a level that changes animates; a name or the charging state just redraws.
        if (moved) {
            _from = std::move(from);
            if (isVisible()) {
                _fill->stop();
                _fill->start();
            }
            else {
                _progress = 1;
            }
        }
        QStringList description;
        for (const auto &ring : _rings) {
            description.push_back(
                ring.level.has_value()
                    ? QStringLiteral("%1 %2%%3")
                          .arg(ring.name)
                          .arg(*ring.level)
                          .arg(IsLow(ring) ? QStringLiteral(", ") + _low : QString{})
                    : QStringLiteral("%1 —").arg(ring.name));
        }
        setAccessibleName(description.join(QStringLiteral(", ")));
        UpdateSweep();
        update();
    }

    // From empty to every level, as the popup opens.
    void Fill()
    {
        std::fill(_from.begin(), _from.end(), 0.0);
        _progress = 0;
        _fill->stop();
        _fill->start();
        UpdateSweep();
    }

protected:
    void showEvent(QShowEvent *event) override
    {
        Card::showEvent(event);
        UpdateSweep();
    }

    void hideEvent(QHideEvent *event) override
    {
        Card::hideEvent(event);
        UpdateSweep();
    }

    void paintEvent(QPaintEvent *event) override
    {
        Card::paintEvent(event);
        const auto f = Fluent::Current();
        QPainter painter{this};
        painter.setRenderHint(QPainter::Antialiasing);
        const qreal column = (width() - 16.0) / std::max<size_t>(3, _rings.size());
        const qreal first = _rings.size() == 1 ? width() / 2.0 : 8 + column / 2;
        for (size_t i = 0; i < _rings.size(); ++i) {
            PaintRing(
                painter, f, _rings[i], Shown(i), QPointF{first + column * i, 16.0 + kRing / 2.0});
        }
    }

private:
    static bool IsLow(const Ring &ring)
    {
        return ring.level.has_value() && *ring.level <= 20 && !ring.charging;
    }

    static qreal Target(const Ring &ring)
    {
        return ring.level.value_or(0) / 100.0;
    }

    qreal Shown(size_t index) const
    {
        const qreal from = index < _from.size() ? _from[index] : 0;
        return from + (Target(_rings[index]) - from) * _progress;
    }

    QFont PercentFont() const
    {
        QFont font = Sized(this->font(), 15, QFont::DemiBold);
        font.setFeature(QFont::Tag{"tnum"}, 1); // figures that do not jiggle as they change
        return font;
    }

    void UpdateSweep()
    {
        const bool charging = std::any_of(_rings.begin(), _rings.end(), [](const Ring &ring) {
            return ring.charging && ring.level.has_value();
        });
        if (charging && isVisible()) {
            if (_sweep->state() != QAbstractAnimation::Running) {
                _sweep->start();
            }
        }
        else {
            _sweep->stop();
        }
    }

    void PaintRing(
        QPainter &painter, const Fluent &f, const Ring &ring, qreal shown, QPointF center) const
    {
        const bool gone = !ring.level.has_value();
        const bool low = IsLow(ring);
        const QRectF circle{
            center.x() - kRingRadius, center.y() - kRingRadius, kRingRadius * 2, kRingRadius * 2};

        QPen track{f.batteryTrack, kRingWidth};
        if (gone) {
            // No battery to show: 3px dashes, 5px apart. Flat caps, or each dash grows by the
            // pen's width and the gaps close.
            track.setCapStyle(Qt::FlatCap);
            track.setDashPattern({3 / kRingWidth, 5 / kRingWidth});
        }
        painter.setPen(track);
        painter.setBrush(Qt::NoBrush);
        painter.drawEllipse(circle);

        if (!gone && shown > 0.001) {
            QPen level{low ? f.critical : f.success, kRingWidth};
            level.setCapStyle(Qt::RoundCap);
            painter.setPen(level);
            const int span = -qRound(std::min(shown, 1.0) * 360 * 16);
            painter.drawArc(circle, 90 * 16, span);

            if (ring.charging) {
                // The sweep shows only inside the filled arc.
                QPainterPath arc;
                arc.arcMoveTo(circle, 90);
                arc.arcTo(circle, 90, span / 16.0);
                QPainterPathStroker stroker;
                stroker.setWidth(kRingWidth);
                stroker.setCapStyle(Qt::RoundCap);
                painter.save();
                painter.setClipPath(stroker.createStroke(arc));
                QPen sweep{
                    WithAlpha(f.dark ? QColor{"#C8F5C0"} : QColor{"#A8E8A8"}, f.dark ? 0.5 : 0.75),
                    kRingWidth};
                sweep.setCapStyle(Qt::RoundCap);
                painter.setPen(sweep);
                painter.drawArc(circle, qRound((90 - _sweepAngle) * 16), -18 * 16);
                painter.restore();
            }
        }

        // The part, drawn in the secondary ink; faint when there is nothing to show.
        QString glyph = QString::fromUtf8(ring.glyph);
        glyph.replace(QStringLiteral("@line"), f.card.name(QColor::HexRgb));
        const QRectF box{
            center.x() - kRing / 2.0, center.y() - kRing / 2.0, qreal(kRing), qreal(kRing)};
        if (gone) {
            // Faded as one layer, so the shapes do not darken where they overlap.
            const qreal dpr = devicePixelRatioF();
            QImage layer{QSize{kRing, kRing} * dpr, QImage::Format_ARGB32_Premultiplied};
            layer.setDevicePixelRatio(dpr);
            layer.fill(Qt::transparent);
            QPainter layerPainter{&layer};
            layerPainter.setRenderHint(QPainter::Antialiasing);
            PaintSvg(
                layerPainter, QRectF{0, 0, qreal(kRing), qreal(kRing)}, glyph, "0 0 76 76",
                f.textSecondary, 1.6, f.textSecondary);
            layerPainter.end();
            painter.save();
            painter.setOpacity(0.35);
            painter.drawImage(box, layer);
            painter.restore();
        }
        else {
            PaintSvg(painter, box, glyph, "0 0 76 76", f.textSecondary, 1.6, f.textSecondary);
        }

        // The percentage, a bolt before it while charging.
        const QFont font = PercentFont();
        const QFontMetricsF metrics{font};
        const QString text = gone ? QStringLiteral("—") : QStringLiteral("%1%").arg(*ring.level);
        const qreal bolt = ring.charging && !gone ? 9 + 3 : 0;
        const qreal textWidth = metrics.horizontalAdvance(text);
        const qreal top = center.y() + kRing / 2.0 + 6;
        const qreal lineHeight = LineHeight(font);
        qreal x = center.x() - (bolt + textWidth) / 2;
        if (bolt > 0) {
            PaintSvg(
                painter, QRectF{x, top + (lineHeight - 13) / 2, 9, 13}, SettingsUi::Icons::kBolt,
                "0 0 10 14", f.success, 1);
            x += bolt;
        }
        painter.setFont(font);
        painter.setPen(low ? f.critical : f.text);
        painter.drawText(
            QRectF{x, top, textWidth + 1, lineHeight}, Qt::AlignLeft | Qt::AlignVCenter, text);
    }

    std::vector<Ring> _rings;
    std::vector<qreal> _from;
    QString _low;
    qreal _progress{1};
    qreal _sweepAngle{0};
    QVariantAnimation *_fill, *_sweep;
};

//
// "Noise control" and, at its right, the mode now on or why there is none.
//
class NoiseHeader : public QWidget
{
public:
    explicit NoiseHeader(QWidget *parent) : QWidget{parent}
    {
        setFixedHeight(static_cast<int>(std::ceil(LineHeight(Sized(font(), 13, QFont::DemiBold)))));
    }

    void SetTexts(const QString &title, const QString &value)
    {
        _title = title;
        _value = value;
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        const auto f = Fluent::Current();
        QPainter painter{this};
        const QRectF area = QRectF{rect()}.adjusted(2, 0, -2, 0);
        const QFont title = Sized(font(), 13, QFont::DemiBold);
        const qreal titleWidth =
            std::min(QFontMetricsF{title}.horizontalAdvance(_title) + 1, area.width() * 0.6);
        painter.setFont(title);
        painter.setPen(f.text);
        painter.drawText(
            QRectF{area.left(), area.top(), titleWidth, area.height()},
            Qt::AlignLeft | Qt::AlignVCenter,
            QFontMetricsF{title}.elidedText(_title, Qt::ElideRight, titleWidth));
        const QFont value = Sized(font(), 12);
        const qreal valueWidth = area.width() - titleWidth - 8;
        painter.setFont(value);
        painter.setPen(f.textSecondary);
        painter.drawText(
            QRectF{area.right() - valueWidth, area.top(), valueWidth, area.height()},
            Qt::AlignRight | Qt::AlignVCenter,
            QFontMetricsF{value}.elidedText(_value, Qt::ElideRight, valueWidth));
    }

private:
    QString _title, _value;
};

//
// A round toggle: a 48px disc with a drawn icon, the setting's name below, and its state.
//
class RoundToggle : public QAbstractButton
{
public:
    RoundToggle(const char *icon, const char *viewBox, qreal stroke, QWidget *parent)
        : QAbstractButton{parent}, _icon{icon}, _viewBox{viewBox}, _stroke{stroke}
    {
        setCheckable(true);
        setAttribute(Qt::WA_Hover);
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::TabFocus);
    }

    void SetLayout(const QFont &nameFont, qreal nameHeight)
    {
        _nameFont = nameFont;
        _nameHeight = nameHeight;
        update();
    }

    // "On" or "Off" follows the toggle; an unknown setting shows a dash and cannot be used.
    void SetStateTexts(const QString &on, const QString &off)
    {
        _on = on;
        _off = off;
        update();
    }

    void SetKnown(bool known)
    {
        _known = known;
        setEnabled(known);
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        const auto f = Fluent::Current();
        const auto discs = Discs(f.dark);
        QPainter painter{this};
        painter.setRenderHint(QPainter::Antialiasing);
        if (!isEnabled()) {
            painter.setOpacity(0.45);
        }
        const bool on = isChecked() && _known;
        const bool down = isDown() && isEnabled();
        const bool hovered = underMouse() && isEnabled();
        QColor fill = on ? (down ? f.accentPressed : (hovered ? f.accentHover : f.accent))
                         : (down ? discs.offPressed : (hovered ? discs.offHover : discs.off));

        painter.save();
        painter.translate(width() / 2.0, kDisc / 2.0);
        if (down) {
            painter.scale(0.96, 0.96);
        }
        painter.setPen(Qt::NoPen);
        painter.setBrush(fill);
        painter.drawEllipse(QRectF{-kDisc / 2.0, -kDisc / 2.0, qreal(kDisc), qreal(kDisc)});
        PaintSvg(
            painter, QRectF{-10, -10, 20, 20}, QString::fromUtf8(_icon),
            QString::fromLatin1(_viewBox), on ? f.onAccent : f.text, _stroke);
        painter.restore();

        const qreal top = kDisc + 6;
        painter.setFont(_nameFont);
        painter.setPen(f.text);
        painter.drawText(
            QRectF{4, top, width() - 8.0, _nameHeight},
            Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap, text());
        const QFont value = Sized(font(), 12);
        painter.setFont(value);
        painter.setPen(f.textSecondary);
        painter.drawText(
            QRectF{4, top + _nameHeight, width() - 8.0, LineHeight(value)},
            Qt::AlignHCenter | Qt::AlignTop, _known ? (on ? _on : _off) : QStringLiteral("—"));
    }

private:
    const char *_icon, *_viewBox;
    qreal _stroke;
    QFont _nameFont;
    qreal _nameHeight{0};
    QString _on, _off;
    bool _known{false};
};

//
// The three round toggles on an even grid. Their names may wrap between words; every column
// keeps the same rows, so the discs, names and states line up whatever a name wraps to.
//
class ToggleCard : public Card
{
public:
    explicit ToggleCard(QWidget *parent) : Card{parent}
    {
        _toggles = {
            new RoundToggle{kIconConversation, "0 0 20 20", 1.5, this},
            new RoundToggle{SettingsUi::Icons::kSpeakerLoud, "0 0 16 16", 1.4, this},
            new RoundToggle{kIconLatency, "0 0 20 20", 1.5, this},
        };
        QSizePolicy policy{QSizePolicy::Preferred, QSizePolicy::Fixed};
        policy.setHeightForWidth(true);
        setSizePolicy(policy);
    }

    RoundToggle *At(size_t index) const
    {
        return _toggles[index];
    }

    void Relayout()
    {
        updateGeometry();
        Place();
    }

    bool hasHeightForWidth() const override
    {
        return true;
    }

    int heightForWidth(int width) const override
    {
        const qreal column = Column(width);
        const QFont name = NameFont(column);
        return static_cast<int>(std::ceil(
            14 + kDisc + 6 + NameHeight(name, column) + LineHeight(Sized(font(), 12)) + 12));
    }

    QSize sizeHint() const override
    {
        return {kWidth - 2 * kPadding, heightForWidth(kWidth - 2 * kPadding)};
    }

protected:
    void resizeEvent(QResizeEvent *event) override
    {
        Card::resizeEvent(event);
        Place();
    }

private:
    static qreal Column(int width)
    {
        return (width - 12.0) / 3;
    }

    // 12px, a half pixel smaller at a time down to 10.5px, until no word is wider than its column.
    QFont NameFont(qreal column) const
    {
        for (qreal size = 12; size > 10.5; size -= 0.5) {
            const QFontMetricsF metrics{Sized(font(), size)};
            bool fits = true;
            for (const auto *toggle : _toggles) {
                for (const auto &word : toggle->text().split(QLatin1Char(' '), Qt::SkipEmptyParts))
                {
                    fits = fits && metrics.horizontalAdvance(word) <= column - 8;
                }
            }
            if (fits) {
                return Sized(font(), size);
            }
        }
        return Sized(font(), 10.5);
    }

    qreal NameHeight(const QFont &font, qreal column) const
    {
        const QFontMetricsF metrics{font};
        const qreal line = LineHeight(font);
        qreal lines = 1;
        for (const auto *toggle : _toggles) {
            const QRectF bounds = metrics.boundingRect(
                QRectF{0, 0, column - 8, 1000}, Qt::AlignHCenter | Qt::TextWordWrap,
                toggle->text());
            lines = std::max(lines, std::round(bounds.height() / metrics.lineSpacing()));
        }
        return lines * line;
    }

    void Place()
    {
        const qreal column = Column(width());
        const QFont name = NameFont(column);
        const qreal nameHeight = NameHeight(name, column);
        const int height = this->height() - 14 - 12;
        for (size_t i = 0; i < _toggles.size(); ++i) {
            const int left = qRound(6 + column * i);
            const int right = qRound(6 + column * (i + 1));
            _toggles[i]->setGeometry(left, 14, right - left, height);
            _toggles[i]->SetLayout(name, nameHeight);
        }
    }

    std::array<RoundToggle *, 3> _toggles{};
};

} // namespace ControlCenterParts

using namespace ControlCenterParts;

ControlCenter::ControlCenter(QWidget *parent)
    : QWidget{parent, Qt::Popup | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint},
      _header{new Header{this}}, _batteries{new BatteryCard{this}}, _notice{new QFrame{this}},
      _noticeText{new QLabel{_notice}}, _noticeAction{new SettingsUi::Button{_notice}},
      _noiseCard{new Card{this}}, _noiseHeader{new NoiseHeader{_noiseCard}},
      _noise{new SettingsUi::NoiseControl{_noiseCard}}, _toggles{new ToggleCard{this}},
      _settingsLink{new FlatButton{nullptr, this}}, _connect{new SettingsUi::Button{this}},
      _more{new FlatButton{kIconMore, this}}, _overflow{new TrayMenu{this}},
      _actionUpdate{new QAction{this}}, _actionAbout{new QAction{this}},
      _actionQuit{new QAction{this}}, _opening{new QVariantAnimation{this}}
{
    setObjectName("controlCenter");
    setAttribute(Qt::WA_TranslucentBackground);
    setProperty(Theme::Manager::kSkipDwmProperty, true);

    _notice->setObjectName("controlCenterNotice");
    _noticeText->setWordWrap(true);
    _noticeText->setTextFormat(Qt::PlainText);
    auto *noticeLayout = new QHBoxLayout{_notice};
    noticeLayout->setContentsMargins(10, 9, 10, 9);
    noticeLayout->setSpacing(10);
    noticeLayout->addWidget(_noticeText, 1);
    noticeLayout->addWidget(_noticeAction, 0, Qt::AlignVCenter);
    _notice->hide();

    auto *noiseLayout = new QVBoxLayout{_noiseCard};
    noiseLayout->setContentsMargins(10, 12, 10, 12);
    noiseLayout->setSpacing(8);
    noiseLayout->addWidget(_noiseHeader);
    _noise->SetStyle(SettingsUi::NoiseControl::Style::ControlCenter);
    noiseLayout->addWidget(_noise);

    auto *footer = new QHBoxLayout;
    footer->setContentsMargins(0, 2, 0, 0);
    footer->setSpacing(6);
    footer->addWidget(_settingsLink);
    footer->addStretch(1);
    footer->addWidget(_connect);
    footer->addWidget(_more);

    auto *layout = new QVBoxLayout{this};
    layout->setContentsMargins(
        kShadow + kPadding, kShadow + kPadding, kShadow + kPadding, kShadow + kPadding);
    layout->setSpacing(kGap);
    layout->addWidget(_header);
    layout->addWidget(_batteries);
    layout->addWidget(_notice);
    layout->addWidget(_noiseCard);
    layout->addWidget(_toggles);
    layout->addLayout(footer);

    _overflow->addAction(_actionUpdate);
    _overflow->addAction(_actionAbout);
    _overflow->addSeparator();
    _overflow->addAction(_actionQuit);
    TrayMenu::SetIcon(_actionAbout, SettingsUi::Icons::kAbout);
    TrayMenu::SetIcon(_actionQuit, kIconQuit);

    // Light or dark, saved like the settings window's Appearance choice; the popup stays open
    // and every open window cross-fades into the new theme.
    connect(_header->ThemeButton(), &QAbstractButton::clicked, this, [] {
        const bool dark = Theme::Manager::Instance().IsDark();
        Theme::CrossFadeToMode(dark ? Theme::Mode::Light : Theme::Mode::Dark);
        Core::Settings::ModifiableAccess()->appearance_mode =
            dark ? Core::Settings::AppearanceMode::Light : Core::Settings::AppearanceMode::Dark;
    });
    connect(_settingsLink, &QAbstractButton::clicked, this, [this] {
        hide();
        emit AirPodsSettingsRequested();
    });
    connect(_connect, &QAbstractButton::clicked, this, [this] {
        hide();
        emit QuickConnectRequested();
    });
    connect(_more, &QAbstractButton::clicked, this, &ControlCenter::OpenOverflow);
    connect(_noticeAction, &QAbstractButton::clicked, this, [this] {
        if (AapStatus::CanRepair(_aapAvailability)) {
            emit RepairRequested();
        }
        else {
            hide();
            emit BluetoothSettingsRequested();
        }
    });
    connect(_noise, &SettingsUi::NoiseControl::Activated, this, [this](int index) {
        if (index >= 0 && static_cast<size_t>(index) < _shownModes.size()) {
            emit ListeningModeRequested(_shownModes[static_cast<size_t>(index)]);
        }
    });
    connect(_toggles->At(0), &QAbstractButton::clicked, this, [this](bool checked) {
        emit ConversationAwarenessRequested(checked);
    });
    connect(_toggles->At(1), &QAbstractButton::clicked, this, [this](bool checked) {
        emit PersonalizedVolumeRequested(checked);
    });
    connect(_toggles->At(2), &QAbstractButton::clicked, this, [this](bool checked) {
        _lowAudioLatency = checked;
        emit LowAudioLatencyRequested(checked);
    });
    connect(_actionUpdate, &QAction::triggered, this, [this] {
        hide();
        if (_updateVersion.isEmpty()) {
            emit CheckForUpdatesRequested();
        }
        else {
            emit UpdateRequested();
        }
    });
    connect(_actionAbout, &QAction::triggered, this, [this] {
        hide();
        emit AboutRequested();
    });
    connect(_actionQuit, &QAction::triggered, this, [this] {
        hide();
        emit QuitRequested();
    });

    // Opens with a short rise from the tray and a fade, as Windows' own flyouts do.
    _opening->setDuration(180);
    _opening->setEasingCurve(QEasingCurve::OutExpo);
    _opening->setStartValue(0.0);
    _opening->setEndValue(1.0);
    connect(_opening, &QVariantAnimation::valueChanged, this, [this](const QVariant &value) {
        const qreal t = value.toReal();
        setWindowOpacity(t);
        move(_restingPos + QPoint{0, qRound(_rise * (1 - t))});
    });
    // The last frame is not always delivered as the end value; land exactly where it rests.
    connect(_opening, &QAbstractAnimation::finished, this, [this] {
        setWindowOpacity(1);
        move(_restingPos);
    });

    connect(
        &Theme::Manager::Instance(), &Theme::Manager::Changed, this, &ControlCenter::ApplyTheme);
    ApplyTheme();
    Retranslate();
}

void ControlCenter::SetStatus(Status status)
{
    _status = status;
    if (status != Status::Updating) {
        _state.reset();
    }
    Refresh();
}

void ControlCenter::SetState(const std::optional<Core::AirPods::State> &state)
{
    _state = state;
    if (state.has_value()) {
        _status = Status::Updating;
    }
    Refresh();
}

void ControlCenter::SetBoundName(const QString &name)
{
    _boundName = name;
    Refresh();
}

void ControlCenter::SetAapAvailability(Core::Aap::Availability availability)
{
    _aapAvailability = availability;
    Refresh();
}

void ControlCenter::SetRepairing(bool repairing)
{
    _repairing = repairing;
    Refresh();
}

void ControlCenter::SetLowAudioLatency(bool enabled)
{
    _lowAudioLatency = enabled;
    Refresh();
}

void ControlCenter::SetUpdateVersion(const QString &version)
{
    _updateVersion = version;
    Retranslate();
}

void ControlCenter::Retranslate()
{
    _settingsLink->setText(tr("AirPods settings…"));
    _settingsLink->setAccessibleName(_settingsLink->text());
    UpdateThemeButton();
    _more->setAccessibleName(tr("More"));
    _more->setToolTip(_more->accessibleName());
    _toggles->At(0)->setText(tr("Conversation awareness"));
    _toggles->At(1)->setText(tr("Personalized volume"));
    _toggles->At(2)->setText(tr("Low audio latency"));
    for (size_t i = 0; i < 3; ++i) {
        _toggles->At(i)->setAccessibleName(_toggles->At(i)->text());
        _toggles->At(i)->SetStateTexts(tr("On"), tr("Off"));
    }
    _toggles->At(2)->setToolTip(tr("May cause a faint hiss"));
    _actionUpdate->setText(
        _updateVersion.isEmpty() ? tr("Check for updates")
                                 : tr("Update to %1").arg(_updateVersion));
    TrayMenu::SetIcon(
        _actionUpdate, _updateVersion.isEmpty() ? SettingsUi::Icons::kUpdate : kIconDownload);
    TrayMenu::SetAccent(_actionUpdate, !_updateVersion.isEmpty());
    _actionAbout->setText(tr("About"));
    _actionQuit->setText(tr("Quit"));
    _toggles->Relayout();
    Refresh();
}

void ControlCenter::Refresh()
{
    using Core::Aap::Availability;
    const bool connected = _status == Status::Updating && _state.has_value();
    const bool ready = _aapAvailability == Availability::Ready;

    // The header: their name, how they are, and what to do while they are away.
    QString name = connected ? _state->displayName : QString{};
    if (name.isEmpty()) {
        name = _boundName;
    }
    if (name.isEmpty() && connected && _state->model != Core::AirPods::Model::Unknown) {
        name = Helper::ToString(_state->model);
    }
    if (name.isEmpty()) {
        name = QStringLiteral("AirPods");
    }
    QString status, hint;
    switch (_status) {
    case Status::Updating:
        status = connected && _state->model != Core::AirPods::Model::Unknown
                     ? tr("Connected · %1").arg(Helper::ToString(_state->model))
                     : tr("Connected");
        break;
    case Status::Unavailable:
        status = tr("Bluetooth is off");
        break;
    case Status::Unbind:
        status = tr("Not set up");
        hint = DisplayableStatus(Status::Unbind);
        break;
    default:
        status = tr("Not connected");
        hint = tr("Open the case or put on your AirPods");
        break;
    }
    _header->SetTexts(name, status, hint);

    // The rings: left, right and case, or the one battery of a pair without a case.
    const auto level = [](const Core::AirPods::Battery &battery) -> std::optional<int> {
        return battery.Available() ? std::optional<int>{battery.Value()} : std::nullopt;
    };
    std::vector<BatteryCard::Ring> rings;
    if (connected && Core::AirPods::HasSingleBattery(_state->model)) {
        rings.push_back(
            {kHeadphones, level(_state->pods.left.battery), _state->pods.left.isCharging,
             tr("Battery")});
    }
    else if (connected) {
        rings.push_back(
            {kLeftPod, level(_state->pods.left.battery), _state->pods.left.isCharging, tr("Left")});
        rings.push_back(
            {kRightPod, level(_state->pods.right.battery), _state->pods.right.isCharging,
             tr("Right")});
        rings.push_back(
            {kCase, level(_state->caseBox.battery), _state->caseBox.isCharging, tr("Case")});
    }
    else {
        rings = {
            {kLeftPod, {}, false, tr("Left")},
            {kRightPod, {}, false, tr("Right")},
            {kCase, {}, false, tr("Case")}};
    }
    _batteries->SetRings(std::move(rings), tr("Low"));

    // A notice only where there is something to do: repair the helper, or turn Bluetooth on.
    if (AapStatus::CanRepair(_aapAvailability)) {
        _noticeText->setText(AapStatus::Reason(_aapAvailability));
        _noticeAction->setText(AapStatus::RepairAction());
        _noticeAction->setEnabled(!_repairing);
        _notice->show();
    }
    else if (_status == Status::Unavailable) {
        _noticeText->setText(DisplayableStatus(Status::Unavailable));
        _noticeAction->setText(tr("Open Bluetooth settings"));
        _noticeAction->setEnabled(true);
        _notice->show();
    }
    else {
        _notice->hide();
    }

    // Noise control: only the modes this model has; dimmed with the reason when unavailable.
    const Core::Aap::Controls controls = connected ? _state->controls : Core::Aap::Controls{};
    const auto mode = controls.listeningMode;
    _shownModes =
        connected ? Core::AirPods::SupportedListeningModes(_state->model, mode)
                  : std::vector<Core::Aap::ListeningMode>{
                        Core::Aap::ListeningMode::Off, Core::Aap::ListeningMode::NoiseCancellation,
                        Core::Aap::ListeningMode::Transparency, Core::Aap::ListeningMode::Adaptive};
    const std::array modeNames{
        tr("Off"), tr("Noise cancellation"), tr("Transparency"), tr("Adaptive")};
    QStringList items;
    std::optional<int> selected;
    for (size_t i = 0; i < _shownModes.size(); ++i) {
        const auto index = static_cast<size_t>(_shownModes[i]) - 1;
        items.push_back(index < modeNames.size() ? modeNames[index] : QString{});
        if (mode == _shownModes[i]) {
            selected = static_cast<int>(i);
        }
    }
    _noiseCard->setVisible(!_shownModes.empty());
    _noise->SetItems(items);
    const bool noiseUsable = connected && ready && selected.has_value();
    _noise->SetSelected(noiseUsable ? selected : std::nullopt);
    _noise->setEnabled(noiseUsable);
    QString noiseValue;
    if (connected) {
        noiseValue = !ready                 ? AapStatus::Short(_aapAvailability)
                     : selected.has_value() ? items[*selected]
                                            : AapStatus::NotReported();
    }
    _noiseHeader->SetTexts(tr("Noise control"), noiseValue);

    // The AirPods' own toggles are known only while their settings channel is up.
    const auto setToggle = [](RoundToggle *toggle, std::optional<bool> value) {
        toggle->SetKnown(value.has_value());
        toggle->setChecked(value.value_or(false));
    };
    setToggle(_toggles->At(0), connected && ready ? controls.conversationAwareness : std::nullopt);
    setToggle(_toggles->At(1), connected && ready ? controls.personalizedVolume : std::nullopt);
    setToggle(_toggles->At(2), _lowAudioLatency); // this PC's own setting

    // Away AirPods come back with a connect; otherwise quick connect switches audio to them.
    const bool away = _status == Status::Disconnected;
    _connect->setText(away ? tr("Connect") : tr("Quick connect"));
    _connect->SetKind(away ? SettingsUi::Button::Kind::Accent : SettingsUi::Button::Kind::Standard);

    Relayout();
}

void ControlCenter::UpdateThemeButton()
{
    const bool dark = Theme::Manager::Instance().IsDark();
    auto *button = _header->ThemeButton();
    button->SetIcon(dark ? kIconSun : kIconMoon);
    button->setAccessibleName(dark ? tr("Switch to light mode") : tr("Switch to dark mode"));
    button->setToolTip(button->accessibleName());
}

void ControlCenter::ApplyTheme()
{
    const auto f = Fluent::Current();
    UpdateThemeButton();
    setStyleSheet(
        QStringLiteral("QWidget#controlCenter { font-family: %1; }").arg(Theme::SystemUiFontCss()));
    _notice->setStyleSheet(
        QStringLiteral("QFrame#controlCenterNotice { background: %1; border: 1px solid %2; "
                       "border-radius: 10px; }"
                       "QFrame#controlCenterNotice QLabel { color: %3; background: transparent; "
                       "border: none; font-size: 12px; }")
            .arg(f.cautionFill.name(), f.cautionBorder.name(), f.text.name()));
    update();
    for (auto *child : findChildren<QWidget *>()) {
        child->update();
    }
}

void ControlCenter::Relayout()
{
    setFixedWidth(kWidth + 2 * kShadow);
    layout()->invalidate();
    layout()->activate();
    const int height = layout()->hasHeightForWidth() ? layout()->heightForWidth(width())
                                                     : layout()->sizeHint().height();
    if (height == this->height()) {
        return;
    }
    // Grows upwards from the tray: the edge next to the taskbar stays where it is.
    const int bottom = _restingPos.y() + this->height();
    setFixedHeight(height);
    if (isVisible() && _opening->state() != QAbstractAnimation::Running) {
        _restingPos.setY(bottom - height);
        move(_restingPos);
    }
}

void ControlCenter::Place(const QRect &trayGeometry, const QPoint &fallback)
{
    const QPoint anchor = trayGeometry.isEmpty() ? fallback : trayGeometry.center();
    QScreen *screen = QGuiApplication::screenAt(anchor);
    if (screen == nullptr) {
        screen = QGuiApplication::primaryScreen();
    }
    const QRect available = screen->availableGeometry();
    const int gap = kScreenGap - kShadow; // the shadow may hang over the taskbar
    // Beside the tray: against the taskbar's edge, at the end of the screen the tray is on.
    int x = anchor.x() >= available.center().x() ? available.right() + 1 - width() - gap
                                                 : available.left() + gap;
    if (anchor.x() < available.left()) {
        x = available.left() + gap;
    }
    else if (anchor.x() > available.right()) {
        x = available.right() + 1 - width() - gap;
    }
    const bool top = anchor.y() < available.top(); // a taskbar along the top
    const int y = top ? available.top() + gap : available.bottom() + 1 - height() - gap;
    _restingPos = QPoint{x, y};
    _rise = top ? -8 : 8; // it rises out of the taskbar's side
}

void ControlCenter::Popup(const QRect &trayGeometry, const QPoint &fallback)
{
    Refresh();
    Relayout();
    Place(trayGeometry, fallback);
    _opening->stop();
    setWindowOpacity(0);
    move(_restingPos + QPoint{0, _rise});
    show();
    raise();
    activateWindow();
    _batteries->Fill();
    _opening->start();
}

bool ControlCenter::ClosedJustNow() const
{
    return _closed.isValid() && _closed.elapsed() < 300;
}

void ControlCenter::OpenOverflow()
{
    const QSize size = _overflow->sizeHint();
    // Above the button, its right edge on the button's.
    const QPoint corner = _more->mapToGlobal(QPoint{_more->width(), 0});
    _overflow->popup(QPoint{corner.x() - size.width() + 3, corner.y() - size.height() - 2});
}

void ControlCenter::paintEvent(QPaintEvent *)
{
    const auto f = Fluent::Current();
    QPainter painter{this};
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setCompositionMode(QPainter::CompositionMode_Source);
    painter.fillRect(rect(), Qt::transparent);
    painter.setCompositionMode(QPainter::CompositionMode_SourceOver);
    const QRectF surface = QRectF{rect()}.adjusted(kShadow, kShadow, -kShadow, -kShadow);
    SettingsUi::PaintShadow(painter, surface, kRadius, kShadow - 2, f.dark ? 120 : 64);
    painter.setPen(QPen{f.windowBorder, 1});
    painter.setBrush(f.window);
    painter.drawRoundedRect(surface.adjusted(0.5, 0.5, -0.5, -0.5), kRadius, kRadius);
}

void ControlCenter::changeEvent(QEvent *event)
{
    if (event->type() == QEvent::LanguageChange) {
        ApplyTheme(); // the CJK UI font follows the language
        Retranslate();
    }
    QWidget::changeEvent(event);
}

void ControlCenter::hideEvent(QHideEvent *event)
{
    _closed.start();
    _opening->stop();
    setWindowOpacity(1);
    _overflow->hide();
    QWidget::hideEvent(event);
}

} // namespace Gui
