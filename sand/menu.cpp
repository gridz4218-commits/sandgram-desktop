/*
Sandgram: the main menu as a small card near the own photo. By woyd (@alacud).
License: GPL-3.0-or-later with OpenSSL exception, same as Telegram Desktop.
*/
#include "ui/effects/sand_menu.h"

#include "boxes/contacts_box.h"
#include "boxes/premium_limits_box.h"
#include "core/application.h"
#include "calls/calls_box_controller.h"
#include "core/click_handler_types.h"
#include "data/data_peer_id.h"
#include "data/data_session.h"
#include "data/data_user.h"
#include "data/stickers/data_custom_emoji.h"
#include "info/info_memento.h"
#include "info/stories/info_stories_widget.h"
#include "main/main_account.h"
#include "main/main_domain.h"
#include "main/main_session.h"
#include "mainwindow.h"
#include "mtproto/mtproto_config.h"
#include "settings/sections/settings_main.h"
#include "media/stories/media_stories_post.h"
#include "ui/abstract_button.h"
#include "ui/effects/animations.h"
#include "ui/effects/sand.h"
#include "ui/effects/sand_badges.h"
#include "ui/effects/sand_player.h"
#include "ui/effects/sand_holiday.h"
#include "ui/effects/sand_newyear.h"
#include "ui/effects/sand_tools.h"
#include "ui/effects/sand_update.h"
#include "ui/painter.h"
#include "ui/rp_widget.h"
#include "ui/text/text_custom_emoji.h"
#include "ui/ui_utility.h"
#include "ui/userpic_view.h"
#include "window/window_controller.h"
#include "window/window_session_controller.h"
#include "styles/style_basic.h"
#include "styles/style_menu_icons.h"

#include <QtCore/QPointer>
#include <QtGui/QClipboard>
#include <QtGui/QGuiApplication>
#include <QtGui/QKeyEvent>
#include <QtGui/QMouseEvent>

namespace SandMenu {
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

enum class Look {
	Circle, // White button with an icon.
	Tile, // The icon is above the text.
	Row,
	Clear, // Paints nothing, only a press.
};

class Button final : public Ui::AbstractButton {
public:
	Button(
		QWidget *parent,
		Look look,
		const style::icon *icon,
		const QString &text,
		Fn<void()> callback)
	: AbstractButton(parent)
	, _look(look)
	, _icon(icon)
	, _text(text) {
		setAccessibleName(text);
		setClickedCallback(std::move(callback));
	}

	void setCount(int count) {
		_count = count;
		update();
	}
	void setSwitch(bool on) {
		_switch = on ? 1 : 0;
		update();
	}

protected:
	void onStateChanged(State was, StateChangeSource source) override {
		update();
	}

	void paintEvent(QPaintEvent *e) override {
		if (_look == Look::Clear) {
			return;
		}
		auto p = QPainter(this);
		p.setRenderHint(QPainter::Antialiasing);
		const auto over = isOver() || isDown();
		const auto fg = Ui::Sand::Fg();
		if (_look == Look::Circle) {
			Ui::Sand::PaintCircle(p, rect(), Ui::Sand::Accent());
			_icon->paintInCenter(p, rect(), Ui::Sand::OnAccent());
			return;
		} else if (_look == Look::Tile) {
			Ui::Sand::PaintPanel(
				p,
				rect(),
				over ? Ui::Sand::Hover() : Ui::Sand::Panel(),
				Px(15));
			_icon->paintInCenter(
				p,
				QRect(0, Px(5), width(), Px(26)),
				fg);
			p.setPen(fg);
			auto font = Font(10);
			while (QFontMetrics(font).horizontalAdvance(_text)
				> width() - Px(4)
				&& font.pixelSize() > Px(7)) {
				font.setPixelSize(font.pixelSize() - 1);
			}
			p.setFont(font);
			p.drawText(
				QRect(0, Px(31), width(), Px(15)),
				Qt::AlignCenter,
				_text);
			return;
		}
		if (over) {
			Ui::Sand::PaintPanel(p, rect(), Ui::Sand::Panel());
		}
		_icon->paintInCenter(p, QRect(Px(8), 0, Px(28), height()), fg);
		p.setPen(fg);
		p.setFont(Font(13));
		p.drawText(
			rect().marginsRemoved({ Px(43), 0, Px(48), 0 }),
			Qt::AlignLeft | Qt::AlignVCenter,
			_text);
		if (_count > 0) {
			const auto text = (_count > 99)
				? u"99+"_q
				: QString::number(_count);
			p.setFont(Font(11, true));
			const auto wide = std::max(
				p.fontMetrics().horizontalAdvance(text) + Px(10),
				Px(19));
			const auto area = QRect(
				width() - Px(10) - wide,
				(height() - Px(19)) / 2,
				wide,
				Px(19));
			Ui::Sand::PaintPanel(p, area, Ui::Sand::Hover());
			p.setPen(fg);
			p.drawText(area, Qt::AlignCenter, text);
		}
		if (_switch >= 0) {
			const auto area = QRect(
				width() - Px(10) - Px(34),
				(height() - Px(20)) / 2,
				Px(34),
				Px(20));
			const auto dot = Px(14), skip = Px(3);
			Ui::Sand::PaintPanel(
				p,
				area,
				_switch ? Ui::Sand::Accent() : Ui::Sand::Hover());
			Ui::Sand::PaintCircle(
				p,
				QRect(
					_switch
						? (area.x() + area.width() - skip - dot)
						: (area.x() + skip),
					area.y() + skip,
					dot,
					dot),
				_switch ? Ui::Sand::OnAccent() : Ui::Sand::Sub());
		}
	}

private:
	const Look _look;
	const style::icon *_icon = nullptr;
	const QString _text;
	int _count = 0;
	int _switch = -1;

};

// Version on the left, button on the right, the progress is at the bottom.
class UpdateLine final : public Ui::AbstractButton {
public:
	explicit UpdateLine(QWidget *parent) : AbstractButton(parent) {
		SandUpdate::Value() | rpl::on_next([=](
				const SandUpdate::Status &status) {
			_status = status;
			setAccessibleName(SandUpdate::Text(status)
				+ ' '
				+ SandUpdate::Action(status));
			update();
		}, lifetime());
		setClickedCallback([] { SandUpdate::Next(); });
	}

protected:
	void onStateChanged(State was, StateChangeSource source) override {
		update();
	}

	void paintEvent(QPaintEvent *e) override {
		auto p = QPainter(this);
		Ui::Sand::PaintPanel(p, rect(), Ui::Sand::Panel());
		p.setRenderHint(QPainter::Antialiasing);
		p.setPen(Ui::Sand::Sub());
		p.setFont(Font(12));
		p.drawText(
			rect().marginsRemoved({ Px(14), 0, 0, 0 }),
			Qt::AlignLeft | Qt::AlignVCenter,
			SandUpdate::Text(_status));
		const auto action = SandUpdate::Action(_status);
		if (!action.isEmpty()) {
			using State = SandUpdate::State;
			const auto strong = (_status.state == State::Found)
				|| (_status.state == State::Ready);
			p.setFont(Font(12, true));
			const auto wide = p.fontMetrics().horizontalAdvance(action)
				+ Px(26);
			const auto skip = Px(4);
			const auto area = QRect(
				width() - skip - wide,
				skip,
				wide,
				height() - 2 * skip);
			if (strong) {
				Ui::Sand::PaintPanel(p, area, Ui::Sand::Accent());
			} else if (isOver() || isDown()) {
				Ui::Sand::PaintPanel(p, area, Ui::Sand::Hover());
			}
			p.setPen(strong ? Ui::Sand::OnAccent() : Ui::Sand::Fg());
			p.drawText(area, Qt::AlignCenter, action);
		}
		if (_status.state == SandUpdate::State::Loading) {
			auto clip = QPainterPath();
			clip.addRoundedRect(rect(), height() / 2., height() / 2.);
			p.setClipPath(clip);
			p.fillRect(
				0,
				height() - Px(2),
				width() * _status.percent / 100,
				Px(2),
				Ui::Sand::Accent());
		}
	}

private:
	SandUpdate::Status _status;

};

// Photos of all accounts, one press and the other one is open.
class Accounts final : public Ui::RpWidget {
public:
	Accounts(
		QWidget *parent,
		not_null<Window::SessionController*> controller,
		Fn<void(Fn<void()>)> run);

protected:
	void paintEvent(QPaintEvent *e) override;
	void mouseMoveEvent(QMouseEvent *e) override;
	void leaveEventHook(QEvent *e) override;
	void mousePressEvent(QMouseEvent *e) override;
	void mouseReleaseEvent(QMouseEvent *e) override;

private:
	struct Entry {
		not_null<Main::Account*> account;
		Ui::PeerUserpicView view;
	};

	[[nodiscard]] QRect circle(int index) const;
	[[nodiscard]] int find(QPoint point) const;

	const not_null<Window::SessionController*> _controller;
	const Fn<void(Fn<void()>)> _run;
	std::vector<Entry> _entries;
	int _over = -1;
	int _pressed = -1;

};

[[nodiscard]] std::vector<not_null<Main::Account*>> LoggedIn() {
	auto result = Core::App().domain().orderedAccounts();
	result.erase(
		ranges::remove_if(result, [](not_null<Main::Account*> account) {
			return !account->sessionExists();
		}),
		end(result));
	return result;
}

void Activate(not_null<Main::Account*> account) {
	if (const auto window = Core::App().separateWindowFor(account)) {
		window->activate();
	} else {
		Core::App().domain().maybeActivate(account);
	}
}

void AddAccount(not_null<Window::SessionController*> controller) {
	auto &domain = Core::App().domain();
	domain.removeRedundantAccounts();
	const auto &list = domain.accounts();
	const auto found = ranges::any_of(list, [](const auto &entry) {
		return !entry.account->sessionExists();
	});
	if (!found && int(list.size()) >= domain.maxAccounts()) {
		controller->show(Box(AccountsLimitBox, &controller->session()));
		return;
	}
	controller->window().preventOrInvoke([=] {
		Core::App().setActivePrimaryWindow(&controller->window());
		Core::App().domain().addActivated(MTP::Environment::Production);
	});
}

Accounts::Accounts(
	QWidget *parent,
	not_null<Window::SessionController*> controller,
	Fn<void(Fn<void()>)> run)
: RpWidget(parent)
, _controller(controller)
, _run(std::move(run)) {
	constexpr auto kShown = 5;
	setMouseTracking(true);
	for (const auto &account : LoggedIn()) {
		if (int(_entries.size()) < kShown) {
			_entries.push_back({ .account = account });
		}
	}
}

QRect Accounts::circle(int index) const {
	const auto size = Px(32);
	return QRect(
		Px(8) + index * (size + Px(8)),
		(height() - size) / 2,
		size,
		size);
}

int Accounts::find(QPoint point) const {
	for (auto i = 0; i <= int(_entries.size()); ++i) {
		if (circle(i).contains(point)) {
			return i;
		}
	}
	return -1;
}

void Accounts::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);
	p.setRenderHint(QPainter::Antialiasing);
	Ui::Sand::PaintPanel(p, rect(), Ui::Sand::Panel());
	const auto ratio = style::DevicePixelRatio();
	for (auto i = 0; i != int(_entries.size()); ++i) {
		auto &entry = _entries[i];
		if (!entry.account->sessionExists()) {
			continue;
		}
		const auto area = circle(i);
		const auto active = (entry.account == &_controller->session().account());
		const auto line = Px(2);
		if (active || i == _over) {
			Ui::Sand::PaintCircle(
				p,
				area.marginsAdded({ line, line, line, line }),
				active ? Ui::Sand::Accent() : Ui::Sand::Hover());
			Ui::Sand::PaintCircle(p, area, Ui::Sand::Panel());
		}
		const auto photo = active
			? area.marginsRemoved({ line, line, line, line })
			: area;
		p.drawImage(photo, PeerData::GenerateUserpicImage(
			entry.account->session().user(),
			entry.view,
			photo.width() * ratio));
	}
	const auto plus = circle(_entries.size());
	Ui::Sand::PaintCircle(p, plus, Ui::Sand::Hover());
	auto pen = QPen((_over == int(_entries.size()))
		? Ui::Sand::Fg()
		: Ui::Sand::Sub());
	pen.setWidthF(Px(16) / 10.);
	pen.setCapStyle(Qt::RoundCap);
	p.setPen(pen);
	const auto center = QRectF(plus).center();
	const auto arm = Px(6);
	p.drawLine(center - QPointF(arm, 0), center + QPointF(arm, 0));
	p.drawLine(center - QPointF(0, arm), center + QPointF(0, arm));
}

void Accounts::mouseMoveEvent(QMouseEvent *e) {
	const auto over = find(e->pos());
	if (_over != over) {
		_over = over;
		setCursor((over >= 0) ? style::cur_pointer : style::cur_default);
		update();
	}
}

void Accounts::leaveEventHook(QEvent *e) {
	_over = -1;
	update();
}

void Accounts::mousePressEvent(QMouseEvent *e) {
	_pressed = find(e->pos());
}

void Accounts::mouseReleaseEvent(QMouseEvent *e) {
	const auto index = std::exchange(_pressed, -1);
	if (index < 0 || find(e->pos()) != index) {
		return;
	} else if (index == int(_entries.size())) {
		const auto raw = _controller;
		_run([=] { AddAccount(raw); });
		return;
	}
	const auto account = _entries[index].account;
	_run((account == &_controller->session().account())
		? Fn<void()>()
		: Fn<void()>([=] { Activate(account); }));
}

class Card final : public Ui::RpWidget {
public:
	Card(QWidget *parent, not_null<Window::SessionController*> controller);

	void hideAnimated();

protected:
	void paintEvent(QPaintEvent *e) override;

private:
	void run(Fn<void()> callback);

	const not_null<Window::SessionController*> _controller;
	const not_null<UserData*> _user;
	const QString _id;
	Ui::PeerUserpicView _view;
	std::unique_ptr<Ui::Text::CustomEmoji> _mark;
	QRect _photo;
	int _height = 0;

};

class Overlay final : public Ui::RpWidget {
public:
	Overlay(
		QWidget *parent,
		not_null<Window::SessionController*> controller,
		QPoint center);

	void hideAnimated(Fn<void()> done = nullptr);

protected:
	void paintEvent(QPaintEvent *e) override;
	void mousePressEvent(QMouseEvent *e) override;
	void keyPressEvent(QKeyEvent *e) override;

private:
	void animate(bool shown);
	void place();

	const not_null<Window::SessionController*> _controller;
	const QPoint _center;
	object_ptr<Card> _card;
	QPixmap _cache;
	Ui::Animations::Simple _shown;
	Fn<void()> _done;
	bool _hiding = false;

};

Card::Card(QWidget *parent, not_null<Window::SessionController*> controller)
: RpWidget(parent)
, _controller(controller)
, _user(controller->session().user())
, _id(QString::number(peerToUser(_user->id).bare)) {
	const auto width = Px(256), pad = Px(8);
	const auto inner = width - 2 * pad;
	_photo = QRect(pad + Px(10), pad + Px(8), Px(46), Px(46));
	if (const auto mark = SandBadges::Mark(_user)) {
		_mark = _user->owner().customEmojiManager().create(
			mark,
			[=] { update(); });
	}
	const auto add = [&](
			QRect area,
			Look look,
			const style::icon *icon,
			const QString &text,
			Fn<void()> callback) {
		const auto result = Ui::CreateChild<Button>(
			this,
			look,
			icon,
			text,
			std::move(callback));
		result->setGeometry(area);
		result->show();
		return result;
	};
	const auto raw = _controller;
	add(
		_photo,
		Look::Clear,
		nullptr,
		Word("My profile", "Мой профиль"),
		[=] { run([=] {
			raw->showSection(Info::Stories::MakeMyProfile(
				raw->session().user()));
		}); });
	add(
		QRect(
			_photo.x() + _photo.width() + Px(10),
			_photo.y() + _photo.height() / 2,
			Px(130),
			Px(22)),
		Look::Clear,
		nullptr,
		Word("Copy the ID", "Скопировать ID"),
		[=] {
			QGuiApplication::clipboard()->setText(_id);
			raw->showToast(Word("The ID is copied", "ID скопирован"));
		});
	add(
		QRect(
			width - pad - Px(4) - Px(36),
			_photo.y() + Px(5),
			Px(36),
			Px(36)),
		Look::Circle,
		&st::menuIconSettings,
		Word("Settings", "Настройки"),
		[=] { run([=] { raw->showSettings(::Settings::SandgramId()); }); });

	auto top = _photo.y() + _photo.height() + Px(14);
	const auto gap = Px(5);
	const auto accounts = Ui::CreateChild<Accounts>(
		this,
		raw,
		[=](Fn<void()> callback) { run(std::move(callback)); });
	accounts->setGeometry(pad, top, inner, Px(46));
	accounts->show();
	top += Px(46) + gap;
	const auto tile = (inner - 3 * gap) / 4;
	const auto tiles = std::array{
		std::tuple(
			&st::menuIconSavedMessages,
			Word("Saved", "Избранное"),
			Fn<void()>([=] {
				raw->showPeerHistory(raw->session().user());
			})),
		std::tuple(
			&st::menuIconProfile,
			Word("Contacts", "Контакты"),
			Fn<void()>([=] { raw->show(PrepareContactsBox(raw)); })),
		std::tuple(
			&st::menuIconPhone,
			Word("Calls", "Звонки"),
			Fn<void()>([=] { ::Calls::ShowCallsBox(raw); })),
		std::tuple(
			&st::menuIconStoryPost,
			Word("Story", "История"),
			Fn<void()>([=] {
				const auto self = raw->session().user();
				if (Media::Stories::CanPostStory(self)) {
					Media::Stories::PostStory(raw, self);
				} else {
					raw->showToast(Word(
						"Telegram does not allow stories here now",
						"Telegram сейчас не даёт выложить историю"));
				}
			})),
	};
	auto left = pad;
	for (const auto &[icon, text, callback] : tiles) {
		add(
			QRect(left, top, tile, Px(52)),
			Look::Tile,
			icon,
			text,
			[=, copy = callback] { run(copy); });
		left += tile + gap;
	}
	top += Px(52) + gap;

	const auto row = [&](
			const style::icon *icon,
			const QString &text,
			Fn<void()> callback) {
		const auto result = add(
			QRect(pad, top, inner, Px(37)),
			Look::Row,
			icon,
			text,
			std::move(callback));
		top += Px(37);
		return result;
	};
	row(
		&st::menuIconChatBubble,
		Word("Waiting for an answer", "Ждут ответа"),
		[=] { run([=] { SandTools::ShowWaiting(raw); }); }
	)->setCount(SandTools::WaitingCount(&raw->session()));
	row(
		&st::menuIconSoundOn,
		Word("My music", "Моя музыка"),
		[=] { run([=] { SandPlayer::Show(raw, true); }); });
	if (SandNewYear::Season()) {
		row(
			&st::menuIconPremium,
			Word("New Year", "Новый год"),
			[=] { run([=] { SandHoliday::ShowMenu(raw); }); });
	}
	row(
		&st::menuIconGroups,
		Word("New group", "Новая группа"),
		[=] { run([=] { raw->showNewGroup(); }); });
	row(
		&st::menuIconChannel,
		Word("New channel", "Новый канал"),
		[=] { run([=] { raw->showNewChannel(); }); });
	const auto winter = std::make_shared<Button*>(nullptr);
	*winter = row(
		&st::menuIconNightMode,
		Word("Winter", "Зимний режим"),
		[=] {
			Ui::Sand::SetWinter(Ui::Sand::Winter() ? 0 : 2);
			(*winter)->setSwitch(Ui::Sand::Winter() > 0);
		});
	(*winter)->setSwitch(Ui::Sand::Winter() > 0);
	top += gap;

	const auto line = Ui::CreateChild<UpdateLine>(this);
	line->setGeometry(pad, top, inner, Px(38));
	line->show();
	top += Px(38) + pad;

	resize(width, top);
}

void Card::run(Fn<void()> callback) {
	static_cast<Overlay*>(parentWidget())->hideAnimated(std::move(callback));
}

void Card::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);
	Ui::Sand::PaintPanel(p, rect(), Ui::Sand::Hover(), Px(26));
	Ui::Sand::PaintPanel(
		p,
		rect().marginsRemoved({ 1, 1, 1, 1 }),
		Ui::Sand::Bg(),
		Px(25));
	p.save();
	auto clip = QPainterPath();
	clip.addRoundedRect(
		rect().marginsRemoved({ 1, 1, 1, 1 }),
		Px(25),
		Px(25));
	p.setClipPath(clip);
	Ui::Sand::PaintRing(p, this, _photo, 0.);
	p.restore();
	_user->paintUserpicLeft(
		p,
		_view,
		_photo.x(),
		_photo.y(),
		width(),
		_photo.width());

	const auto left = _photo.x() + _photo.width() + Px(12);
	const auto right = width() - Px(56);
	const auto mark = _mark ? (_mark->width() + Px(4)) : 0;
	p.setFont(Font(15, true));
	p.setPen(Ui::Sand::Fg());
	const auto metrics = p.fontMetrics();
	const auto name = metrics.elidedText(
		_user->name(),
		Qt::ElideRight,
		right - left - mark);
	const auto line = QRect(left, _photo.y() + Px(3), right - left, Px(21));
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
	p.setFont(Font(11));
	p.setPen(Ui::Sand::Sub());
	const auto id = u"ID "_q + _id;
	const auto below = QRect(left, _photo.y() + Px(25), right - left, Px(17));
	p.drawText(below, Qt::AlignLeft | Qt::AlignVCenter, id);
}

Overlay::Overlay(
	QWidget *parent,
	not_null<Window::SessionController*> controller,
	QPoint center)
: RpWidget(parent)
, _controller(controller)
, _center(center)
, _card(this, controller) {
	setFocusPolicy(Qt::StrongFocus);
	static_cast<Ui::RpWidget*>(parent)->sizeValue(
	) | rpl::on_next([=](QSize size) {
		setGeometry(QRect(QPoint(), size));
		place();
	}, lifetime());
	show();
	raise();
	setFocus();
	animate(true);
}

void Overlay::place() {
	const auto skip = Px(8);
	const auto x = std::max(_center.x() - Px(30), skip);
	const auto y = std::max(_center.y() - Px(31), skip);
	_card->move(
		std::min(x, std::max(width() - _card->width() - skip, 0)),
		std::max(std::min(y, height() - skip - _card->height()), 0));
}

void Overlay::animate(bool shown) {
	_card->show();
	_cache = Ui::GrabWidget(_card.data(), QRect(), Qt::transparent);
	_card->hide();
	_shown.start([=] {
		update();
		if (_shown.animating()) {
			return;
		}
		_cache = QPixmap();
		if (!_hiding) {
			_card->show();
			return;
		}
		// Without it Qt gives the focus to the search field.
		if (hasFocus()) {
			_controller->widget()->setInnerFocus();
		}
		hide();
		deleteLater();
	}, shown ? 0. : 1., shown ? 1. : 0., shown ? 220 : 140, anim::easeOutCirc);
}

void Overlay::hideAnimated(Fn<void()> done) {
	if (_hiding) {
		return;
	}
	_hiding = true;
	// It takes all the clicks to the very end, so the second one
	// does not get to the chats behind.
	animate(false);
	if (hasFocus()) {
		_controller->widget()->setInnerFocus();
	}
	if (done) {
		crl::on_main(_controller, std::move(done));
	}
}

void Overlay::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);
	const auto shown = _shown.value(_hiding ? 0. : 1.);
	p.fillRect(e->rect(), QColor(0, 0, 0, int(140 * shown)));
	if (_cache.isNull()) {
		return;
	}
	const auto scale = 0.72 + 0.28 * shown;
	const auto area = _card->geometry();
	const auto origin = QPointF(
		area.x() + Px(28),
		area.y() + Px(28));
	p.setRenderHint(QPainter::SmoothPixmapTransform);
	p.setOpacity(shown);
	p.translate(origin);
	p.scale(scale, scale);
	p.translate(-origin);
	p.drawPixmap(area.topLeft(), _cache);
}

void Overlay::mousePressEvent(QMouseEvent *e) {
	if (!_hiding && !_card->geometry().contains(e->pos())) {
		hideAnimated();
	}
}

void Overlay::keyPressEvent(QKeyEvent *e) {
	if (e->key() == Qt::Key_Escape) {
		hideAnimated();
	} else {
		RpWidget::keyPressEvent(e);
	}
}

} // namespace

void Show(
		not_null<Window::SessionController*> controller,
		QPoint globalCenter) {
	const auto body = controller->widget()->bodyWidget();
	static auto Shown = QPointer<Overlay>();
	if (Shown) {
		return;
	}
	Shown = Ui::CreateChild<Overlay>(
		body,
		controller,
		globalCenter.isNull()
			? QPoint(Px(39), Px(57))
			: body->mapFromGlobal(globalCenter));
}

void NextAccount(not_null<Window::SessionController*> controller) {
	const auto list = LoggedIn();
	const auto now = not_null<Main::Account*>(
		&controller->session().account());
	const auto i = ranges::find(list, now);
	if (list.size() < 2 || i == end(list)) {
		controller->showToast(Word(
			"There is only one account here",
			"Здесь только один аккаунт"));
		return;
	}
	const auto next = (i + 1 == end(list)) ? list.front() : *(i + 1);
	crl::on_main(next, [=] { Activate(next); });
}

} // namespace SandMenu
