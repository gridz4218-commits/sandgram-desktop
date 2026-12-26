/*
Sandgram: a picture made of chosen messages. By woyd (@alacud).
License: GPL-3.0-or-later with OpenSSL exception, same as Telegram Desktop.
*/
#pragma once

namespace Window {
class SessionController;
} // namespace Window

namespace SandPicture {

// While it is on, the names and the photos of people are not painted.
[[nodiscard]] bool HideNames();
void SetHideNames(bool hide);

// Both pictures have a transparent background, a chat of sand is added here.
void Show(
	not_null<Window::SessionController*> controller,
	QImage open,
	QImage hidden);

} // namespace SandPicture
