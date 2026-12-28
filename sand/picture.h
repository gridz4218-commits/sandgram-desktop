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

// The names are hidden from the start, chosen in the settings.
[[nodiscard]] bool WithoutNames();
void SetWithoutNames(bool enabled);

// The messages are painted for the picture now, not for the screen.
[[nodiscard]] bool Shooting();

// One message in the list.
struct Part {
	int top = 0;
	int height = 0;
};

// Paints these messages twice, with the names and without them.
void Make(
	not_null<Window::SessionController*> controller,
	not_null<QWidget*> list,
	std::vector<Part> parts);

} // namespace SandPicture
