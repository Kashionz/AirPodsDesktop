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
#include <functional>

#include <QSystemTrayIcon>

#include "../Core/AirPods.h"
#include "../Core/QuickConnect.h"
#include "../Core/Update.h"
#include "Base.h"
#include "TrayActivation.h"
#include "SettingsWindow.h"
#include "NotificationWindow.h"
#include "LowBatteryAlert.h"

namespace Gui {

class ControlCenter;

class TrayIcon : public QWidget
{
    Q_OBJECT

public:
    explicit TrayIcon(
        std::function<int()> getCurrentLocaleIndex, Core::QuickConnect::Controller &quickConnect);

    void ShowMessage(
        const QString &title, const QString &text,
        QSystemTrayIcon::MessageIcon icon = QSystemTrayIcon::Information);

    void UpdateState(const Core::AirPods::State &state);
    void SetBoundDeviceName(const QString &name);
    void Unavailable();
    void Disconnect();
    void Unbind();
    void VersionUpdateAvailable(const Core::Update::ReleaseInfo &releaseInfo);
    // Route C: whether the AirPods' own settings can be used, and why not; offers the repair
    // when another driver took the bridge's radio.
    void SetAapAvailability(Core::Aap::Availability availability);
    void AapRepairFinished(Core::Aap::RepairResult result);
    // Opens the Control Center at `position` (the taskbar button's right-click).
    void ShowContextMenu(const QPoint &position);

Q_SIGNALS:
    void OnTrayIconBatteryChangedSafely(Core::Settings::TrayIconBatteryBehavior value);
    void OnLowAudioLatencyChangedSafely(bool enabled);
    void ShowMainWindowRequested();
    void UserUpdateRequested(const Core::Update::ReleaseInfo &releaseInfo);
    void ToolTipChanged(const QString &text);
    void ListeningModeRequested(Core::Aap::ListeningMode mode);
    void AapRepairRequested();
    void ConversationAwarenessRequested(bool enabled);
    void PersonalizedVolumeRequested(bool enabled);
    void PressAndHoldModesRequested(uint8_t modeBits); // Core::Aap::ModeBit() bits
    void OneBudNoiseCancellationRequested(bool enabled);
    void AdaptiveStrengthRequested(uint8_t level);
    void SleepDetectionRequested(bool enabled);
    void PressAndHoldDurationRequested(uint8_t duration);
    void ToneVolumeRequested(uint8_t level);

private:
    struct IconRenderState {
        std::optional<QString> text;
        bool showUpdateDot{false};

        bool operator==(const IconRenderState &rhs) const = default;
    };

    QSystemTrayIcon *_tray = new QSystemTrayIcon{this};
    // Opens on right-click in place of a menu (DESIGN.md, Control Center).
    ControlCenter *_controlCenter;
    Core::Aap::Availability _aapAvailability{Core::Aap::Availability::NoBridge};
    LowBatteryAlert _lowBatteryAlert;
    Core::Settings::TrayIconBatteryBehavior _trayIconBatteryBehavior{
        Core::Settings::TrayIconBatteryBehavior::Disable};
    Status _status{Status::Unavailable};
    std::optional<Core::AirPods::State> _airPodsState;
    QString _boundName; // the bound AirPods' name, shown while they are away
    std::optional<Core::Update::ReleaseInfo> _updateReleaseInfo;
    std::optional<IconRenderState> _lastIconRenderState;
    Core::QuickConnect::Controller &_quickConnect;
    NotificationWindow *_notification = new NotificationWindow{this};

    void ShowMainWindow();
    void Repaint();
    void UpdateControlCenter();
    void RequestRepair();
    void ExecuteTrayActivation(TrayActivationAction action);

    static std::optional<QImage>
    GenerateIcon(int size, const std::optional<QString> &optText, const std::optional<QColor> &dot);

    void OnNewVersionClicked();
    void ShowSettingsPage(SettingsWindow::Page page);
    void OnSettingsClicked();
    void OnAboutClicked();
    void OnIconClicked(QSystemTrayIcon::ActivationReason reason);
    void OnQuickConnectOutcome(Core::QuickConnect::Outcome outcome, const QString &deviceName);
    void OnTrayIconBatteryChanged(Core::Settings::TrayIconBatteryBehavior value);
    void OnLowAudioLatencyChanged(bool enabled);

protected:
    SettingsWindow _settingsWindow;

    UTILS_QT_REGISTER_LANGUAGECHANGE(QWidget, [this] { Repaint(); });
};
} // namespace Gui
