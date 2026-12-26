/*
Sandgram: own check marks, visible only in Sandgram. By woyd (@alacud).
License: GPL-3.0-or-later with OpenSSL exception, same as Telegram Desktop.
*/
#pragma once

#include "ui/text/text_custom_emoji.h"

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

// The own badge of Sandgram, it is drawn without any emoji pack.
inline constexpr auto kOwnMark = DocumentId(0x53616E64677261ULL);
[[nodiscard]] std::unique_ptr<Ui::Text::CustomEmoji> MakeOwnMark(
	Fn<void()> update);

// The badge falls into sand and gathers again.
void Play();

[[nodiscard]] DocumentId Mark(not_null<const PeerData*> peer);
[[nodiscard]] QString Title(not_null<const PeerData*> peer);

[[nodiscard]] bool Admin(not_null<Main::Session*> session);
// Opens the chat with the author, the words about the version are ready.
void Report(not_null<Window::SessionController*> controller);

void ShowPanel(not_null<Window::SessionController*> controller);

} // namespace SandBadges
