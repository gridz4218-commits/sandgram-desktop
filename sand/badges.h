/*
Sandgram: own check marks, visible only in Sandgram. By woyd (@alacud).
License: GPL-3.0-or-later with OpenSSL exception, same as Telegram Desktop.
*/
#pragma once

#include "base/object_ptr.h"
#include "ui/rp_widget.h"

#include <QtCore/QDate>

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

// The badge of the first versions, a paper plane.
inline constexpr auto kOwnMark = DocumentId(0x53616E64677261ULL);

struct Given {
	DocumentId mark = 0;
	QString title;
	QDate till; // Null is forever.

	friend inline bool operator==(const Given&, const Given&) = default;
};
[[nodiscard]] std::vector<Given> Marks(not_null<const PeerData*> peer);

// The badges stand before the name, the emoji status stays after it.
// Both return the place that they take together with the skip.
[[nodiscard]] int Width(PeerData *peer, int height);
int Paint(
	QPainter &p,
	PeerData *peer,
	QPoint position,
	int height,
	QColor color);

// Who the person is, for the profile.
[[nodiscard]] object_ptr<Ui::RpWidget> Card(
	not_null<QWidget*> parent,
	not_null<PeerData*> peer);
[[nodiscard]] rpl::producer<bool> CardShown(not_null<PeerData*> peer);

[[nodiscard]] bool Admin(not_null<Main::Session*> session);
// Opens the chat with the author, the words about the version are ready.
void Report(not_null<Window::SessionController*> controller);

void ShowPanel(not_null<Window::SessionController*> controller);

} // namespace SandBadges
