/*
Sandgram: sections of the settings on the left. By woyd (@alacud).
License: GPL-3.0-or-later with OpenSSL exception, same as Telegram Desktop.
*/
#pragma once

#include "ui/rp_widget.h"
#include "settings/settings_type.h"

namespace Window {
class SessionController;
} // namespace Window

namespace SandNav {

class Column final : public Ui::RpWidget {
public:
	Column(
		QWidget *parent,
		not_null<Window::SessionController*> controller,
		::Settings::Type active);

	[[nodiscard]] static int Width();

protected:
	void paintEvent(QPaintEvent *e) override;
	void mouseMoveEvent(QMouseEvent *e) override;
	void mousePressEvent(QMouseEvent *e) override;
	void leaveEventHook(QEvent *e) override;

private:
	struct Entry {
		::Settings::Type type = nullptr;
		const style::icon *icon = nullptr;
		QString text;
	};

	[[nodiscard]] QRect row(int index) const;
	[[nodiscard]] int find(QPoint point) const;
	void setOver(int index);

	const not_null<Window::SessionController*> _controller;
	std::vector<Entry> _entries;
	std::unique_ptr<Ui::Text::CustomEmoji> _mark;
	::Settings::Type _active = nullptr;
	int _over = -1;

};

} // namespace SandNav
