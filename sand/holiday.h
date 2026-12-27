/*
Sandgram: cards, greetings and the results of the year. By woyd (@alacud).
License: GPL-3.0-or-later with OpenSSL exception, same as Telegram Desktop.
*/
#pragma once

#include "base/unique_qptr.h"

namespace Ui {
class RpWidget;
} // namespace Ui

namespace Window {
class SessionController;
} // namespace Window

namespace SandHoliday {

// Everything for the New Year in one place.
void ShowMenu(not_null<Window::SessionController*> controller);

// A capsule below the chats till the midnight, null when it is over.
[[nodiscard]] base::unique_qptr<Ui::RpWidget> CreateCountdown(
	not_null<QWidget*> parent,
	not_null<Window::SessionController*> controller,
	Fn<void()> changed);

} // namespace SandHoliday
