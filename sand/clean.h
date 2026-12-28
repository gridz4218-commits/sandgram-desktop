/*
Sandgram: leaving forgotten channels and groups. By woyd (@alacud).
License: GPL-3.0-or-later with OpenSSL exception, same as Telegram Desktop.
*/
#pragma once

namespace Window {
class SessionController;
} // namespace Window

namespace SandClean {

// Channels and groups that were not read for a long time, nothing is left
// without a confirmation.
void Show(not_null<Window::SessionController*> controller);

} // namespace SandClean
