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

#include "TrayIcon.h"

#include <QApplication>
#include <QCursor>
#include <QDesktopServices>
#include <QFont>
#include <QPainter>
#include <QSvgRenderer>
#include <QUrl>

#include "AapStatus.h"
#include "ControlCenter.h"
#include "Utils.h"

#include <Config.h>
namespace Gui {

TrayIcon::TrayIcon(
    std::function<int()> getCurrentLocaleIndex, Core::QuickConnect::Controller &quickConnect)
    : _controlCenter{new ControlCenter{this}}, _quickConnect{quickConnect},
      _settingsWindow{std::move(getCurrentLocaleIndex), quickConnect}
{
    connect(_tray, &QSystemTrayIcon::activated, this, &TrayIcon::OnIconClicked);
    connect(
        &_quickConnect, &Core::QuickConnect::Controller::OutcomeChanged, this,
        &TrayIcon::OnQuickConnectOutcome);

    connect(
        this, &TrayIcon::OnTrayIconBatteryChangedSafely, this, &TrayIcon::OnTrayIconBatteryChanged);
    connect(
        this, &TrayIcon::OnLowAudioLatencyChangedSafely, this, &TrayIcon::OnLowAudioLatencyChanged);

    // The Control Center's requests: the AirPods' own settings leave through our signals, this
    // PC's settings and the app's windows are handled here.
    connect(
        _controlCenter, &ControlCenter::ListeningModeRequested, this,
        &TrayIcon::ListeningModeRequested);
    connect(
        _controlCenter, &ControlCenter::ConversationAwarenessRequested, this,
        &TrayIcon::ConversationAwarenessRequested);
    connect(
        _controlCenter, &ControlCenter::PersonalizedVolumeRequested, this,
        &TrayIcon::PersonalizedVolumeRequested);
    connect(_controlCenter, &ControlCenter::LowAudioLatencyRequested, this, [](bool enabled) {
        Core::Settings::ModifiableAccess()->low_audio_latency = enabled;
    });
    connect(
        _controlCenter, &ControlCenter::AirPodsSettingsRequested, this,
        &TrayIcon::OnSettingsClicked);
    connect(_controlCenter, &ControlCenter::AppSettingsRequested, this, [this] {
        ShowSettingsPage(SettingsWindow::Page::General);
    });
    connect(_controlCenter, &ControlCenter::QuickConnectRequested, this, [this] {
        _quickConnect.Request();
    });
    connect(_controlCenter, &ControlCenter::RepairRequested, this, &TrayIcon::RequestRepair);
    connect(_controlCenter, &ControlCenter::BluetoothSettingsRequested, this, [] {
        QDesktopServices::openUrl(QUrl{QStringLiteral("ms-settings:bluetooth")});
    });
    connect(_controlCenter, &ControlCenter::UpdateRequested, this, &TrayIcon::OnNewVersionClicked);
    connect(_controlCenter, &ControlCenter::CheckForUpdatesRequested, this, [this] {
        OnAboutClicked();
        _settingsWindow.CheckForUpdates();
    });
    connect(_controlCenter, &ControlCenter::AboutRequested, this, &TrayIcon::OnAboutClicked);
    connect(_controlCenter, &ControlCenter::QuitRequested, this, [] {
        Utils::Qt::QuitApplicationSafely();
    });

    // The settings window offers the AirPods' own settings too; its requests leave through ours.
    connect(
        &_settingsWindow, &SettingsWindow::ListeningModeRequested, this,
        &TrayIcon::ListeningModeRequested);
    connect(
        &_settingsWindow, &SettingsWindow::PressAndHoldModesRequested, this,
        &TrayIcon::PressAndHoldModesRequested);
    connect(
        &_settingsWindow, &SettingsWindow::PressAndHoldDurationRequested, this,
        &TrayIcon::PressAndHoldDurationRequested);
    connect(
        &_settingsWindow, &SettingsWindow::AdaptiveStrengthRequested, this,
        &TrayIcon::AdaptiveStrengthRequested);
    connect(
        &_settingsWindow, &SettingsWindow::PersonalizedVolumeRequested, this,
        &TrayIcon::PersonalizedVolumeRequested);
    connect(
        &_settingsWindow, &SettingsWindow::ConversationAwarenessRequested, this,
        &TrayIcon::ConversationAwarenessRequested);
    connect(
        &_settingsWindow, &SettingsWindow::SleepDetectionRequested, this,
        &TrayIcon::SleepDetectionRequested);
    connect(
        &_settingsWindow, &SettingsWindow::OneBudNoiseCancellationRequested, this,
        &TrayIcon::OneBudNoiseCancellationRequested);
    connect(
        &_settingsWindow, &SettingsWindow::ToneVolumeRequested, this,
        &TrayIcon::ToneVolumeRequested);
    // "Check for updates" on the About page asks like the Control Center's update entry does.
    connect(
        &_settingsWindow, &SettingsWindow::UpdateAvailable, this, &TrayIcon::UserUpdateRequested);
    // The settings window's notice offers the same repair.
    connect(&_settingsWindow, &SettingsWindow::AapRepairRequested, this, &TrayIcon::RequestRepair);

    _tray->setIcon(qApp->windowIcon());
    _tray->show();
    UpdateControlCenter();
}

void TrayIcon::UpdateControlCenter()
{
    _controlCenter->SetBoundName(_boundName);
    if (_status == Status::Updating && _airPodsState.has_value()) {
        _controlCenter->SetState(_airPodsState);
    }
    else {
        _controlCenter->SetStatus(_status);
    }
}

void TrayIcon::RequestRepair()
{
    _controlCenter->SetRepairing(true);
    emit AapRepairRequested();
}

void TrayIcon::UpdateState(const Core::AirPods::State &state)
{
    _status = Status::Updating;
    _airPodsState = state;
    _settingsWindow.UpdateState(state);
    if (const auto level = _lowBatteryAlert.Update(state);
        level.has_value() && Core::Settings::GetCurrent().low_battery_notification)
    {
        // Name the pod that is low, as an iPhone does (critique F25).
        const auto out = [](const Core::AirPods::PodState &pod) {
            return pod.battery.Available() && !pod.isInCase;
        };
        const bool left = out(state.pods.left) && state.pods.left.battery.Value() == *level;
        const bool right = out(state.pods.right) && state.pods.right.battery.Value() == *level;
        const QString text = Core::AirPods::HasSingleBattery(state.model) || (left && right)
                                 ? tr("Your AirPods are at %1%.").arg(*level)
                             : left ? tr("Your left AirPod is at %1%.").arg(*level)
                                    : tr("Your right AirPod is at %1%.").arg(*level);
        ShowMessage(tr("Low battery"), text);
    }
    Repaint();
}

void TrayIcon::SetBoundDeviceName(const QString &name)
{
    _boundName = name;
    UpdateControlCenter();
    _settingsWindow.SetBoundDeviceName(name);
}

void TrayIcon::Unavailable()
{
    _status = Status::Unavailable;
    _airPodsState.reset();
    _settingsWindow.ClearState();
    Repaint();
}

void TrayIcon::Disconnect()
{
    // No device is bound yet, so "Waiting for Binding" outranks "Disconnected". The scanner
    // reports itself available on every (re)start, and that must not overwrite this state.
    if (_status == Status::Unbind) {
        return;
    }

    _status = Status::Disconnected;
    _airPodsState.reset();
    _settingsWindow.ClearState();
    _lowBatteryAlert.Reset();
    Repaint();
}

void TrayIcon::Unbind()
{
    _status = Status::Unbind;
    _airPodsState.reset();
    _settingsWindow.ClearState();
    _lowBatteryAlert.Reset();
    Repaint();
}

void TrayIcon::VersionUpdateAvailable(const Core::Update::ReleaseInfo &releaseInfo)
{
    _updateReleaseInfo = releaseInfo;
    _controlCenter->SetUpdateVersion(releaseInfo.version.toString());
    Repaint();
}

void TrayIcon::SetAapAvailability(Core::Aap::Availability availability)
{
    const bool wasTaken = AapStatus::CanRepair(_aapAvailability);
    _aapAvailability = availability;
    _settingsWindow.SetAapAvailability(availability);
    _controlCenter->SetAapAvailability(availability);
    _controlCenter->SetRepairing(false);
    const bool taken = AapStatus::CanRepair(availability);
    if (taken && !wasTaken) {
        ShowMessage(
            tr("Noise control is unavailable"),
            tr("Another Bluetooth driver, for example from Windows Update, replaced the one that "
               "noise control and 1% battery levels need. Choose Repair in the Control Center or "
               "in Settings."),
            QSystemTrayIcon::Warning);
    }
}

void TrayIcon::AapRepairFinished(Core::Aap::RepairResult result)
{
    using Core::Aap::RepairResult;
    _controlCenter->SetRepairing(false);
    _settingsWindow.AapRepairFinished();
    switch (result) {
    case RepairResult::Repaired:
    case RepairResult::NothingToRepair:
        ShowMessage(
            tr("Repaired"),
            tr("Bluetooth restarts briefly; noise control returns once the AirPods reconnect."));
        break;
    case RepairResult::RebootRequired:
        ShowMessage(
            tr("Restart required"),
            tr("The repair is done. Restart Windows to bring noise control back."),
            QSystemTrayIcon::Warning);
        break;
    case RepairResult::Declined:
        break;
    case RepairResult::NotInstalled:
        ShowMessage(
            tr("Repair unavailable"),
            tr("The repair tool is missing from the Bluetooth helper. Reinstall the helper to get "
               "it back."),
            QSystemTrayIcon::Warning);
        break;
    case RepairResult::Failed:
        ShowMessage(
            tr("Repair failed"),
            tr("Restart Windows and try again. If it still fails, reinstall the Bluetooth "
               "helper; the details are in the logs folder under Settings › General."),
            QSystemTrayIcon::Warning);
        break;
    }
}

void TrayIcon::ShowMainWindow()
{
    emit ShowMainWindowRequested();
}

void TrayIcon::ShowContextMenu(const QPoint &position)
{
    _controlCenter->Popup(QRect{}, position);
}

void TrayIcon::Repaint()
{
    UpdateControlCenter();

    QString toolTipContent;
    Core::AirPods::Battery minBattery;

    switch (_status) {
    case Status::Unavailable:
    case Status::Disconnected:
    case Status::Unbind:
        toolTipContent = DisplayableStatus(_status);
        break;
    case Status::Updating: {
        if (!_airPodsState.has_value()) {
            break;
        }
        const auto &state = _airPodsState.value();

        toolTipContent += state.displayName;

        const auto strLeft{tr("Left")}, strRight{tr("Right")}, strCase{tr("Case")},
            strCharging{tr("charging")};

        const auto textCharging = QString{" (%1)"}.arg(strCharging),
                   textPlaceHolder = QString{"\n%1: %2%%3"};

        if (Core::AirPods::HasSingleBattery(state.model)) {
            if (state.pods.left.battery.Available()) {
                const auto batteryValue = state.pods.left.battery.Value();
                toolTipContent += textPlaceHolder.arg(tr("Battery"))
                                      .arg(batteryValue)
                                      .arg(state.pods.left.isCharging ? textCharging : QString{});
                minBattery = batteryValue;
            }
            break;
        }

        // clang-format off
        if (state.pods.left.battery.Available()) {
            const auto batteryValue = state.pods.left.battery.Value();

            toolTipContent += textPlaceHolder
                .arg(strLeft)
                .arg(batteryValue)
                .arg(state.pods.left.isCharging ? textCharging : QString{});

            minBattery = batteryValue;
        }

        if (state.pods.right.battery.Available()) {
            const auto batteryValue = state.pods.right.battery.Value();

            toolTipContent += textPlaceHolder
                .arg(strRight)
                .arg(batteryValue)
                .arg(state.pods.right.isCharging ? textCharging : QString{});

            if (minBattery.Available() && batteryValue < minBattery.Value() ||
                !minBattery.Available()) {
                minBattery = batteryValue;
            }
        }

        if (state.caseBox.battery.Available()) {
            toolTipContent += textPlaceHolder
                .arg(strCase)
                .arg(state.caseBox.battery.Value())
                .arg(state.caseBox.isCharging ? textCharging : QString{});
        }
        // clang-format on
        break;
    }
    default:
        APD_ASSERT(false);
    }

    if (_updateReleaseInfo.has_value()) {
        toolTipContent += '\n' + tr("Update to %1").arg(_updateReleaseInfo->version.toString());
    }

    const auto toolTip = "AirPodsDesktop\n" + toolTipContent.trimmed();
    _tray->setToolTip(toolTip);
    emit ToolTipChanged(toolTip);

    // RepaintIcon

    std::optional<QString> iconText;

    do {
        if (minBattery.Available()) {
            const auto drawBattery = [&] {
                switch (_trayIconBatteryBehavior) {
                case Core::Settings::TrayIconBatteryBehavior::Disable:
                    return false;
                case Core::Settings::TrayIconBatteryBehavior::WhenLowBattery:
                    return minBattery.IsLowBattery();
                case Core::Settings::TrayIconBatteryBehavior::Always:
                    return true;
                default:
                    return false;
                }
            }();

            if (drawBattery) {
                iconText = QString::number(minBattery.Value());
                break;
            }
        }

        iconText.reset();
    } while (false);

    static const QColor kNewVersionAvailableDot = Qt::yellow;
    const IconRenderState nextIconRenderState{
        .text = iconText,
        .showUpdateDot = _updateReleaseInfo.has_value(),
    };

    if (_lastIconRenderState == nextIconRenderState) {
        return;
    }

    auto optIcon = GenerateIcon(
        64, nextIconRenderState.text,
        nextIconRenderState.showUpdateDot ? std::optional<QColor>{kNewVersionAvailableDot}
                                          : std::nullopt);
    if (optIcon.has_value()) {
        _tray->setIcon(QIcon{QPixmap::fromImage(optIcon.value())});
        _lastIconRenderState = nextIconRenderState;
    }
}

std::optional<QImage> TrayIcon::GenerateIcon(
    int size, const std::optional<QString> &optText, const std::optional<QColor> &dot)
{
    QImage result{size, size, QImage::Format_ARGB32};
    QPainter painter{&result};

    result.fill(Qt::transparent);

    QSvgRenderer{QString{Config::QrcIconSvg}}.render(&painter);

    painter.setRenderHint(QPainter::Antialiasing);

    painter.save();
    do {
        if (!optText.has_value() || optText->isEmpty()) {
            break;
        }
        const auto &text = optText.value();

        static std::unordered_map<int, std::optional<QFont>> trayIconFonts;

        const auto &adjustFont = [](const QString &family,
                                    int desiredSize) -> std::optional<QFont> {
            int lastHeight = 0;

            for (int i = 1; i < 100; i++) {
                QFont font{family, i};
                font.setBold(true);

                int currentHeight = QFontMetrics{font}.height();
                if (currentHeight == desiredSize ||
                    lastHeight < desiredSize && currentHeight > desiredSize) [[unlikely]]
                {
                    LOG(Info,
                        "Found a suitable font for the tray icon. "
                        "Family: '{}', desiredSize: '{}', fontHeight: '{}', fontSize: '{}'",
                        family, desiredSize, currentHeight, i);
                    return font;
                }
                lastHeight = currentHeight;
            }

            LOG(Warn,
                "Cannot find a suitable font for the tray icon. Family: '{}', desiredSize: "
                "'{}'",
                family, desiredSize);

            return std::nullopt;
        };

        auto textHeight = size * 0.8;

        if (!trayIconFonts.contains(textHeight)) {
            trayIconFonts[textHeight] = adjustFont(qApp->font().family(), textHeight);
        }

        const auto &optFont = trayIconFonts[textHeight];
        if (!optFont.has_value()) {
            break;
        }
        const auto &font = optFont.value();
        const auto &fontMetrics = QFontMetrics{font};

        const auto textWidth = fontMetrics.horizontalAdvance(text);
        textHeight = fontMetrics.height();

        constexpr auto kMargin = QSizeF{2, 0};

        const auto textRect = QRectF{
            (double)size - textWidth - kMargin.width(), size - textHeight - kMargin.height(),
            (double)textWidth, textHeight};
        const auto bgRect = QRectF{
            textRect.left() - kMargin.width(), textRect.top() - kMargin.height(),
            textRect.width() + kMargin.width() * 2, textRect.height() + kMargin.height() * 2};

        painter.setPen(Qt::white);
        painter.setBrush(QColor{255, 36, 66});
        painter.setFont(font);

        painter.drawRoundedRect(bgRect, 10, 10);
        painter.drawText(textRect, text);

    } while (false);
    painter.restore();

    painter.save();
    do {
        if (!dot.has_value()) {
            break;
        }

        const double dotDiameter = size * 0.4;

        painter.setBrush(dot.value());
        painter.drawEllipse(QRectF{size - dotDiameter, 0, dotDiameter, dotDiameter});
    } while (false);
    painter.restore();

    return result;
}

void TrayIcon::OnNewVersionClicked()
{
    APD_ASSERT(_updateReleaseInfo.has_value());

    _controlCenter->SetUpdateVersion({});

    auto releaseInfo = std::move(_updateReleaseInfo.value());
    _updateReleaseInfo.reset();
    Repaint();

    emit UserUpdateRequested(releaseInfo);
}

void TrayIcon::ShowSettingsPage(SettingsWindow::Page page)
{
    _settingsWindow.ShowPage(page);
    _settingsWindow.show();
    _settingsWindow.raise();
    _settingsWindow.activateWindow();
}

void TrayIcon::OnSettingsClicked()
{
    // The AirPods' settings: the home page, unless a category of it is open already.
    if (!_settingsWindow.isVisible() ||
        _settingsWindow.CurrentPage() == SettingsWindow::Page::About ||
        _settingsWindow.CurrentPage() == SettingsWindow::Page::General)
    {
        ShowSettingsPage(SettingsWindow::Page::Home);
        return;
    }
    ShowSettingsPage(_settingsWindow.CurrentPage());
}

void TrayIcon::OnAboutClicked()
{
    ShowSettingsPage(SettingsWindow::Page::About);
}

void TrayIcon::OnIconClicked(QSystemTrayIcon::ActivationReason reason)
{
    ExecuteTrayActivation(GetTrayActivationAction(reason, _quickConnect.IsEnabled()));
}

void TrayIcon::ExecuteTrayActivation(TrayActivationAction action)
{
    if (action == TrayActivationAction::QuickConnect) {
        _quickConnect.Request();
        return;
    }

    if (action == TrayActivationAction::ShowMainWindow) {
        ShowMainWindow();
        return;
    }

    if (action == TrayActivationAction::ShowControlCenter) {
        // The press that closed it (outside the popup, on the icon) must not reopen it.
        if (_controlCenter->isVisible() || _controlCenter->ClosedJustNow()) {
            _controlCenter->hide();
            return;
        }
        _controlCenter->Popup(_tray->geometry(), QCursor::pos());
    }
}

void TrayIcon::OnQuickConnectOutcome(Core::QuickConnect::Outcome outcome, const QString &deviceName)
{
    QString text;
    QSystemTrayIcon::MessageIcon icon = QSystemTrayIcon::Information;

    switch (outcome) {
    case Core::QuickConnect::Outcome::Disabled:
        text = tr("Quick connect is off. Turn it on in Settings › Connection.");
        break;
    case Core::QuickConnect::Outcome::NoDevice:
        text = tr("Choose a Bluetooth audio device in Settings first.");
        icon = QSystemTrayIcon::Warning;
        break;
    case Core::QuickConnect::Outcome::DeviceUnavailable:
        text = tr("The selected device is not available. Turn it on or bring it into range.");
        icon = QSystemTrayIcon::Warning;
        break;
    case Core::QuickConnect::Outcome::AlreadyConnected:
    case Core::QuickConnect::Outcome::Connected:
        _notification->hide();
        ShowMainWindow();
        return;
    case Core::QuickConnect::Outcome::RequestStarted:
        text = tr("Connecting…");
        break;
    case Core::QuickConnect::Outcome::TimedOut:
        text = tr("The connection timed out. Take the AirPods out of the case near this PC "
                  "and click the icon again.");
        icon = QSystemTrayIcon::Warning;
        break;
    case Core::QuickConnect::Outcome::Failed:
        text = tr("Windows could not connect. Take the AirPods out of the case near this PC "
                  "and click the icon again.");
        icon = QSystemTrayIcon::Warning;
        break;
    default:
        return;
    }

    // Titled with the device, so the body is free for what is happening (F34).
    _notification->Show(
        deviceName.isEmpty() ? tr("Quick connect") : deviceName, text,
        icon == QSystemTrayIcon::Warning, outcome == Core::QuickConnect::Outcome::RequestStarted,
        _tray->geometry());
}

void TrayIcon::ShowMessage(
    const QString &title, const QString &text, QSystemTrayIcon::MessageIcon icon)
{
    _notification->Show(
        title, text, icon == QSystemTrayIcon::Warning || icon == QSystemTrayIcon::Critical, false,
        _tray->geometry());
}

void TrayIcon::OnTrayIconBatteryChanged(Core::Settings::TrayIconBatteryBehavior value)
{
    _trayIconBatteryBehavior = value;
    Repaint();
}

void TrayIcon::OnLowAudioLatencyChanged(bool enabled)
{
    _controlCenter->SetLowAudioLatency(enabled);
    _settingsWindow.SetLowAudioLatencyChecked(enabled);
}

} // namespace Gui
