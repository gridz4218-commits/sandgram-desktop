/*
Sandgram: the main menu as a small card near the own photo. By woyd (@alacud).
License: GPL-3.0-or-later with OpenSSL exception, same as Telegram Desktop.
*/
#pragma once

namespace Window {
class SessionController;
} // namespace Window

namespace SandMenu {

// The photo in the corner grows into the card.
void Show(not_null<Window::SessionController*> controller, QPoint globalCenter);

} // namespace SandMenu
