/*
Sandgram: useful things that Telegram does not have. By woyd (@alacud).
License: GPL-3.0-or-later with OpenSSL exception, same as Telegram Desktop.
*/
#pragma once

#include "base/object_ptr.h"
#include "base/timer.h"
#include "ui/abstract_button.h"

class HistoryItem;

namespace Data {
class Thread;
} // namespace Data

namespace Main {
class Session;
} // namespace Main

namespace Window {
class SessionController;
} // namespace Window

namespace SandTools {

enum class Tool {
	Layout, // Text typed in a wrong keyboard layout.
	Undo, // Several seconds to take a message back.
	Quiet, // No sound at night.
	Folders, // Downloads are sorted by their type.
	Plain, // No stories and no similar channels.
};

[[nodiscard]] bool On(Tool tool);
void SetOn(Tool tool, bool enabled);

// Ctrl + Shift + H hides everything in all windows.
void Start();
[[nodiscard]] bool Hidden();
void ToggleHidden();

// The text in the other layout, empty if the text is fine already.
[[nodiscard]] QString OtherLayout(const QString &text);

[[nodiscard]] bool QuietNow(not_null<Data::Thread*> thread);
[[nodiscard]] QString QuietText();
void ShowQuiet(
	not_null<Window::SessionController*> controller,
	Fn<void()> done);

// "Photos/", "Video/", "Audio/" or "Files/", empty if turned off.
[[nodiscard]] QString Folder(const QString &name, const QString &prefix);

// People who wrote last and still have no answer.
void ShowWaiting(not_null<Window::SessionController*> controller);
[[nodiscard]] int WaitingCount(not_null<Main::Session*> session);

// A small round button with a text above the messages field.
class Pill final : public Ui::AbstractButton {
public:
	explicit Pill(QWidget *parent);

	void setText(const QString &text, int maxWidth);

protected:
	void paintEvent(QPaintEvent *e) override;
	void onStateChanged(State was, StateChangeSource source) override;

private:
	QString _text;

};

// The message that is not sent yet, with a button to take it back.
class Held final : public Ui::RpWidget {
public:
	Held(
		QWidget *parent,
		const QString &text,
		Fn<void()> cancel,
		Fn<void()> send);

	void place(QRect area);
	[[nodiscard]] QRect bubble() const;
	[[nodiscard]] QImage picture();

protected:
	void paintEvent(QPaintEvent *e) override;

private:
	void refresh();
	void paintBubble(QPainter &p, QRect rect) const;

	const QString _text;
	const object_ptr<Pill> _cancel;
	const Fn<void()> _send;
	crl::time _till = 0;
	base::Timer _timer;
	QRect _bubble;

};

} // namespace SandTools
