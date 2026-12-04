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

#pragma once

#include <array>
#include <optional>
#include <vector>

#include <QElapsedTimer>
#include <QWidget>

#include "../Core/AirPods.h"
#include "Base.h"

class QAction;
class QFrame;
class QLabel;
class QMenu;
class QVariantAnimation;

namespace Gui {

namespace SettingsUi {
class Button;
class NoiseControl;
} // namespace SettingsUi

namespace ControlCenterParts {
class Header;
class BatteryCard;
class Card;
class NoiseHeader;
class ToggleCard;
class FlatButton;
} // namespace ControlCenterParts

//
// The tray's Control Center: what an iPhone shows about AirPods, in a Fluent popup above the tray
// (DESIGN.md, Control Center). Three battery rings lead; noise control, three round toggles and
// the way to settings, quick connect and quit sit one click below them. It replaces the tray's
// right-click menu; the AirPods' other settings live in the settings window.
//
class ControlCenter : public QWidget
{
    Q_OBJECT

public:
    explicit ControlCenter(QWidget *parent = nullptr);

    void SetStatus(Status status);
    void SetState(const std::optional<Core::AirPods::State> &state);
    void SetBoundName(const QString &name);
    void SetAapAvailability(Core::Aap::Availability availability);
    // While a repair runs, its button waits.
    void SetRepairing(bool repairing);
    void SetLowAudioLatency(bool enabled);
    // A newer version to offer in the overflow menu, or none.
    void SetUpdateVersion(const QString &version);

    // Opens above the tray icon, or at `fallback` when the icon's place is unknown, and fills
    // the rings from empty.
    void Popup(const QRect &trayGeometry, const QPoint &fallback);
    // The click that closed the popup (on the tray icon) must not open it again.
    bool ClosedJustNow() const;

Q_SIGNALS:
    void ListeningModeRequested(Core::Aap::ListeningMode mode);
    void ConversationAwarenessRequested(bool enabled);
    void PersonalizedVolumeRequested(bool enabled);
    void LowAudioLatencyRequested(bool enabled);
    void AirPodsSettingsRequested();
    void AppSettingsRequested();
    void QuickConnectRequested();
    void RepairRequested();
    void BluetoothSettingsRequested();
    void UpdateRequested();
    void CheckForUpdatesRequested();
    void AboutRequested();
    void QuitRequested();

protected:
    void paintEvent(QPaintEvent *event) override;
    void changeEvent(QEvent *event) override;
    void hideEvent(QHideEvent *event) override;

private:
    void Refresh();
    void Retranslate();
    void ApplyTheme();
    void Relayout();
    void Place(const QRect &trayGeometry, const QPoint &fallback);
    void OpenOverflow();

    Status _status{Status::Unavailable};
    std::optional<Core::AirPods::State> _state;
    QString _boundName;
    Core::Aap::Availability _aapAvailability{Core::Aap::Availability::NoBridge};
    bool _repairing{false};
    bool _lowAudioLatency{false};
    QString _updateVersion;
    std::vector<Core::Aap::ListeningMode> _shownModes;

    ControlCenterParts::Header *_header;
    ControlCenterParts::BatteryCard *_batteries;
    QFrame *_notice;
    QLabel *_noticeText;
    SettingsUi::Button *_noticeAction;
    ControlCenterParts::Card *_noiseCard;
    ControlCenterParts::NoiseHeader *_noiseHeader;
    SettingsUi::NoiseControl *_noise;
    ControlCenterParts::ToggleCard *_toggles;
    ControlCenterParts::FlatButton *_settingsLink;
    SettingsUi::Button *_connect;
    ControlCenterParts::FlatButton *_more;
    QMenu *_overflow;
    QAction *_actionUpdate, *_actionAbout, *_actionQuit;

    QVariantAnimation *_opening;
    QPoint _restingPos;
    int _rise{8}; // where it rises from: below, or above for a taskbar along the top
    QElapsedTimer _closed;
};

} // namespace Gui
