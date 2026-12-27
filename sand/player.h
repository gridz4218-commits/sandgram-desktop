/*
Sandgram: the player of music. By woyd (@alacud).
License: GPL-3.0-or-later with OpenSSL exception, same as Telegram Desktop.
*/
#pragma once

#include "base/unique_qptr.h"

namespace Ui {
class RpWidget;
} // namespace Ui

class DocumentData;
class HistoryItem;
class UserData;

namespace Window {
class SessionController;
} // namespace Window

namespace SandPlayer {

// The capsule below the chats, changed is called when it comes or goes.
[[nodiscard]] base::unique_qptr<Ui::RpWidget> CreateBar(
	not_null<QWidget*> parent,
	not_null<Window::SessionController*> controller,
	Fn<void()> changed);

// The large card: the figure of sand and the buttons, the tracks nearby.
void Show(not_null<Window::SessionController*> controller, bool mine = false);

// The section of music instead of the chats, it is opened from the left capsule.
[[nodiscard]] rpl::producer<bool> SectionValue(
	not_null<Window::SessionController*> controller);
[[nodiscard]] bool SectionShown(
	not_null<Window::SessionController*> controller);
void SetSection(not_null<Window::SessionController*> controller, bool shown);
void SetupSection(
	not_null<Ui::RpWidget*> chats,
	not_null<Window::SessionController*> controller);

// Everything above the capsule of the player.
void PlaceSection(not_null<Ui::RpWidget*> chats, int bottomSkip);
// The tracks of the example chats, for pictures only.
void SetDemo(std::vector<not_null<HistoryItem*>> items);

void PaintNote(QPainter &p, QRect area, const QColor &color);

// A small round cover with the progress around it, for the profile.
class MiniCover {
public:
	virtual ~MiniCover() = default;
	virtual void paint(QPainter &p, QRect area, const QColor &line) = 0;

};
[[nodiscard]] std::shared_ptr<MiniCover> CreateMiniCover(
	not_null<QWidget*> widget,
	not_null<DocumentData*> document);

// Plays the music of a profile, false when it is not loaded yet.
bool PlayFrom(
	not_null<Window::SessionController*> controller,
	not_null<UserData*> user,
	not_null<DocumentData*> document);

} // namespace SandPlayer
