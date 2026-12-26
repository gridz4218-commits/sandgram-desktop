/*
Sandgram: sections of the settings on the left. By woyd (@alacud).
License: GPL-3.0-or-later with OpenSSL exception, same as Telegram Desktop.
*/
#include "ui/effects/sand_nav.h"

#include "data/data_session.h"
#include "data/data_user.h"
#include "data/stickers/data_custom_emoji.h"
#include "main/main_session.h"
#include "settings/sections/settings_advanced.h"
#include "settings/sections/settings_calls.h"
#include "settings/sections/settings_chat.h"
#include "settings/sections/settings_folders.h"
#include "settings/sections/settings_information.h"
#include "settings/sections/settings_main.h"
#include "settings/sections/settings_notifications.h"
#include "settings/sections/settings_privacy_security.h"
#include "ui/effects/sand.h"
#include "ui/effects/sand_badges.h"
#include "ui/text/text_custom_emoji.h"
#include "ui/userpic_view.h"
#include "window/window_session_controller.h"
#include "styles/style_basic.h"
#include "styles/style_menu_icons.h"

#include <QtGui/QMouseEvent>

namespace SandNav {
namespace {

using Ui::Sand::Word;

[[nodiscard]] int Px(int value) {
	return style::ConvertScale(value);
}

[[nodiscard]] QFont Font(int size, bool bold = false) {
	auto result = (bold ? st::semiboldFont : st::normalFont)->f;
	result.setPixelSize(Px(size));
	return result;
}

} // namespace

int Column::Width() {
	return Px(212);
}

Column::Column(
	QWidget *parent,
	not_null<Window::SessionController*> controller,
	::Settings::Type active)
: RpWidget(parent)
, _controller(controller)
, _entries({
	{
		::Settings::InformationId(),
		&st::menuIconProfile,
		Word("Account", "Аккаунт"),
	},
	{
		::Settings::SandgramId(),
		&st::menuIconPalette,
		u"Sandgram"_q,
	},
	{
		::Settings::ChatId(),
		&st::menuIconChatBubble,
		Word("Chats and themes", "Чаты и темы"),
	},
	{
		::Settings::NotificationsId(),
		&st::menuIconNotifications,
		Word("Notifications", "Уведомления"),
	},
	{
		::Settings::PrivacySecurityId(),
		&st::menuIconLock,
		Word("Privacy", "Конфиденциальность"),
	},
	{
		::Settings::FoldersId(),
		&st::menuIconShowInFolder,
		Word("Folders", "Папки"),
	},
	{
		::Settings::AdvancedId(),
		&st::menuIconDownload,
		Word("Data and memory", "Данные и память"),
	},
	{
		::Settings::CallsId(),
		&st::menuIconPhone,
		Word("Sound and camera", "Звук и камера"),
	},
	{
		::Settings::MainId(),
		&st::menuIconManage,
		Word("Everything else", "Всё остальное"),
	},
})
, _active(active) {
	setMouseTracking(true);
	const auto user = controller->session().user();
	if (const auto mark = SandBadges::Mark(user)) {
		_mark = user->owner().customEmojiManager().create(
			mark,
			[=] { update(); });
	}
	resize(Width(), 0);
}

QRect Column::row(int index) const {
	const auto high = Px(38);
	return QRect(
		Px(16),
		Px(78) + index * (high + Px(3)),
		width() - Px(24),
		high);
}

int Column::find(QPoint point) const {
	for (auto i = 0; i != int(_entries.size()); ++i) {
		if (row(i).contains(point)) {
			return i;
		}
	}
	return -1;
}

void Column::setOver(int index) {
	if (_over != index) {
		_over = index;
		setCursor((index >= 0) ? style::cur_pointer : style::cur_default);
		update();
	}
}

void Column::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);
	const auto skip = Px(8);
	Ui::Sand::PaintPanel(
		p,
		rect().marginsRemoved({ skip, skip, 0, skip }),
		Ui::Sand::Rail(),
		Px(20));

	const auto user = _controller->session().user();
	const auto photo = QRect(Px(20), Px(22), Px(40), Px(40));
	const auto ratio = style::DevicePixelRatio();
	auto view = Ui::PeerUserpicView();
	p.drawImage(
		photo,
		PeerData::GenerateUserpicImage(user, view, photo.width() * ratio));
	const auto left = photo.x() + photo.width() + Px(10);
	const auto mark = _mark ? (_mark->width() + Px(4)) : 0;
	p.setFont(Font(14, true));
	p.setPen(Ui::Sand::Fg());
	const auto metrics = p.fontMetrics();
	const auto name = metrics.elidedText(
		user->name(),
		Qt::ElideRight,
		width() - left - Px(10) - mark);
	const auto line = QRect(left, Px(23), width() - left, Px(20));
	p.drawText(line, Qt::AlignLeft | Qt::AlignVCenter, name);
	if (_mark) {
		_mark->paint(p, {
			.textColor = Ui::Sand::Fg(),
			.now = crl::now(),
			.position = QPoint(
				left + metrics.horizontalAdvance(name) + Px(4),
				line.y() + (line.height() - _mark->width()) / 2),
		});
	}
	p.setFont(Font(12));
	p.setPen(Ui::Sand::Sub());
	const auto username = user->username();
	p.drawText(
		QRect(left, Px(43), width() - left, Px(18)),
		Qt::AlignLeft | Qt::AlignVCenter,
		username.isEmpty()
			? Word("no username", "без имени пользователя")
			: ('@' + username));

	for (auto i = 0; i != int(_entries.size()); ++i) {
		const auto &entry = _entries[i];
		const auto area = row(i);
		const auto active = (entry.type == _active);
		if (active || i == _over) {
			Ui::Sand::PaintPanel(
				p,
				area,
				active ? Ui::Sand::Accent() : Ui::Sand::Hover());
		}
		const auto color = active ? Ui::Sand::OnAccent() : Ui::Sand::Fg();
		entry.icon->paintInCenter(
			p,
			QRect(area.x() + Px(8), area.y(), Px(28), area.height()),
			color);
		p.setPen(color);
		p.setFont(Font(13, active));
		p.drawText(
			area.marginsRemoved({ Px(43), 0, Px(6), 0 }),
			Qt::AlignLeft | Qt::AlignVCenter,
			p.fontMetrics().elidedText(
				entry.text,
				Qt::ElideRight,
				area.width() - Px(49)));
	}
}

void Column::mouseMoveEvent(QMouseEvent *e) {
	setOver(find(e->pos()));
}

void Column::leaveEventHook(QEvent *e) {
	setOver(-1);
}

void Column::mousePressEvent(QMouseEvent *e) {
	const auto index = find(e->pos());
	if (index < 0 || _entries[index].type == _active) {
		return;
	}
	// After the click is finished, or its end goes to the chats behind.
	_active = _entries[index].type;
	update();
	crl::on_main(this, [=] {
		_controller->showSettings(
			_active,
			Window::SectionShow::Way::ClearStack);
	});
}

} // namespace SandNav
