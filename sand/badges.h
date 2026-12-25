/*
Sandgram: own check marks, visible only in Sandgram. By woyd (@alacud).
License: GPL-3.0-or-later with OpenSSL exception, same as Telegram Desktop.
*/
#pragma once

class PeerData;

namespace Main {
class Session;
} // namespace Main

namespace Window {
class SessionController;
} // namespace Window

namespace SandBadges {

// The list is a public Telegram channel: only its admins may post there,
// so Telegram itself checks who may give the marks. Nothing secret is here.
void Start(not_null<Main::Session*> session);

[[nodiscard]] DocumentId Mark(not_null<const PeerData*> peer);
[[nodiscard]] QString Title(not_null<const PeerData*> peer);

[[nodiscard]] bool Admin(not_null<Main::Session*> session);
void ShowPanel(not_null<Window::SessionController*> controller);

} // namespace SandBadges
