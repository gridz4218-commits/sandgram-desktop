/*
Sandgram: the player of music. By woyd (@alacud).
License: GPL-3.0-or-later with OpenSSL exception, same as Telegram Desktop.
*/
#include "ui/effects/sand_player.h"

#include "base/timer.h"
#include "core/application.h"
#include "core/core_settings.h"
#include "core/shortcuts.h"
#include "data/data_audio_msg_id.h"
#include "data/data_document.h"
#include "data/data_document_media.h"
#include "data/data_file_origin.h"
#include "data/data_media_types.h"
#include "data/data_saved_music.h"
#include "data/data_session.h"
#include "data/data_user.h"
#include "history/history.h"
#include "history/history_item.h"
#include "info/info_controller.h"
#include "info/info_memento.h"
#include "main/main_session.h"
#include "mainwindow.h"
#include "media/audio/media_audio.h"
#include "media/media_common.h"
#include "media/player/media_player_instance.h"
#include "ui/effects/animations.h"
#include "ui/effects/sand.h"
#include "ui/image/image.h"
#include "ui/painter.h"
#include "ui/rp_widget.h"
#include "ui/text/format_song_document_name.h"
#include "ui/text/format_values.h"
#include "ui/ui_utility.h"
#include "window/window_session_controller.h"
#include "styles/style_basic.h"

#include <QtCore/QElapsedTimer>
#include <QtCore/QPointer>
#include <QtGui/QKeyEvent>
#include <QtGui/QMouseEvent>
#include <QtGui/QWheelEvent>
#include <QtSvg/QSvgRenderer>

namespace SandPlayer {
namespace {

using Ui::Sand::Word;
using Type = AudioMsgId::Type;

constexpr auto kSong = Type::Song;

[[nodiscard]] int Px(int value) {
	return style::ConvertScale(value);
}

[[nodiscard]] QFont Font(int size, bool bold = false) {
	auto result = (bold ? st::semiboldFont : st::normalFont)->f;
	result.setPixelSize(Px(size));
	return result;
}

[[nodiscard]] not_null<Media::Player::Instance*> Player() {
	return Media::Player::instance();
}

[[nodiscard]] AudioMsgId Current() {
	return Player()->current(kSong);
}

[[nodiscard]] bool Playing() {
	return Player()->isPlaying(kSong);
}

enum class Sign {
	Play,
	Pause,
	Next,
	Previous,
	Shuffle,
	Repeat,
	RepeatOne,
	Down,
	List,
	Volume,
	Plus,
	Check,
	Note,
};

[[nodiscard]] const char *Path(Sign sign) {
	switch (sign) {
	case Sign::Play: return "M8 5.500v13l10.500-6.500z";
	case Sign::Pause: return "M8.500 6v12M15.500 6v12";
	case Sign::Next: return "M6 6.500v11l8-5.500zM17.500 6.500v11";
	case Sign::Previous: return "M18 6.500v11l-8-5.500zM6.500 6.500v11";
	case Sign::Shuffle: return "M4 7h3l9 10h4M4 17h3l2.500-2.800"
		"M13 9.800 16 7h4M17.500 4.500 20 7l-2.500 2.500"
		"M17.500 14.500 20 17l-2.500 2.500";
	case Sign::Repeat:
	case Sign::RepeatOne: return "M5 11V9.500A2.500 2.500 0 0 1 7.500 7H19"
		"M16.500 4.500 19 7l-2.500 2.500M19 13v1.500a2.500 2.500 0 0 1-2.500 2.500H5"
		"M7.500 19.500 5 17l2.500-2.500";
	case Sign::Down: return "m6 9.500 6 6 6-6";
	case Sign::List: return "M4 7h16M4 12h16M4 17h10";
	case Sign::Volume: return "M5 10v4h3l4 3.500v-11L8 10z"
		"M15.500 9.500a4 4 0 0 1 0 5M18 7a7.500 7.500 0 0 1 0 10";
	case Sign::Plus: return "M12 5v14M5 12h14";
	case Sign::Check: return "m5 12.500 4.500 4.500L19 7.500";
	case Sign::Note: return "M9 17.500V6l10-2v11.500"
		"M6.500 20a2.500 2.500 0 1 0 0-5 2.500 2.500 0 0 0 0 5z"
		"M16.500 18a2.500 2.500 0 1 0 0-5 2.500 2.500 0 0 0 0 5z";
	}
	return "";
}

void PaintSign(
		QPainter &p,
		QRectF area,
		Sign sign,
		const QColor &color,
		double opacity = 1.) {
	const auto filled = (sign == Sign::Play)
		|| (sign == Sign::Next)
		|| (sign == Sign::Previous);
	const auto width = (sign == Sign::Pause) ? 4. : 1.7;
	const auto data = u"<svg xmlns='http://www.w3.org/2000/svg'"
		" viewBox='0 0 24 24'><path d='%1' fill='%2' stroke='%3'"
		" stroke-width='%4' stroke-linecap='round'"
		" stroke-linejoin='round'/></svg>"_q
		.arg(QString::fromLatin1(Path(sign)))
		.arg(filled ? color.name() : u"none"_q)
		.arg(color.name())
		.arg(width);
	auto renderer = QSvgRenderer(data.toLatin1());
	const auto was = p.opacity();
	p.setOpacity(was * opacity);
	renderer.render(&p, area);
	p.setOpacity(was);
}

// The cover, its color and the sand figure of a track.
class Cover final {
public:
	void set(DocumentData *document, FullMsgId context) {
		if (_document == document) {
			refresh();
			return;
		}
		_document = document;
		_media = document ? document->createMediaView() : nullptr;
		_image = QImage();
		_tint = QColor();
		if (_media && document->hasThumbnail()) {
			_media->thumbnailWanted(context);
		}
		refresh();
	}
	bool refresh() {
		if (!_media || !_image.isNull()) {
			return false;
		}
		const auto thumbnail = _media->thumbnail();
		if (!thumbnail) {
			return false;
		}
		const auto original = thumbnail->original();
		const auto side = std::min(original.width(), original.height());
		_image = original.copy(
			(original.width() - side) / 2,
			(original.height() - side) / 2,
			side,
			side);
		_tint = Ui::Sand::MainColor(_image);
		return true;
	}
	void paintRound(QPainter &p, QRect area) const {
		p.save();
		p.setRenderHint(QPainter::Antialiasing);
		p.setRenderHint(QPainter::SmoothPixmapTransform);
		if (_image.isNull()) {
			Ui::Sand::PaintCircle(p, area, Ui::Sand::Bg());
			PaintSign(
				p,
				QRectF(area).marginsRemoved({
					area.width() * 0.26,
					area.width() * 0.26,
					area.width() * 0.26,
					area.width() * 0.26 }),
				Sign::Note,
				Ui::Sand::Sub());
		} else {
			auto path = QPainterPath();
			path.addEllipse(area);
			p.setClipPath(path, Qt::IntersectClip);
			p.drawImage(area, _image);
		}
		p.restore();
	}
	[[nodiscard]] QColor tint() const {
		return _tint;
	}
	[[nodiscard]] bool has() const {
		return !_image.isNull();
	}
	[[nodiscard]] int form() const {
		return _document
			? int(_document->id % uint64(Ui::Sand::FormCount()))
			: 0;
	}

private:
	DocumentData *_document = nullptr;
	std::shared_ptr<Data::DocumentMedia> _media;
	QImage _image;
	QColor _tint;

};

struct Names {
	QString title;
	QString performer;
};

[[nodiscard]] Names NamesFor(not_null<DocumentData*> document) {
	const auto song = document->song();
	auto result = Names();
	if (song) {
		result.title = song->title.trimmed();
		result.performer = song->performer.trimmed();
	}
	if (result.title.isEmpty()) {
		result.title = document->filename().isEmpty()
			? Word("Unknown track", "Без названия")
			: document->filename();
	}
	if (result.performer.isEmpty()) {
		result.performer = Word("Unknown artist", "Неизвестный автор");
	}
	return result;
}

[[nodiscard]] QString DurationText(not_null<DocumentData*> document) {
	return Ui::FormatDurationText(
		std::max(document->duration(), crl::time(0)) / 1000);
}

struct Position {
	double progress = 0.;
	crl::time now = 0;
	crl::time full = 0;
};

[[nodiscard]] Position CurrentPosition() {
	const auto state = Player()->getState(kSong);
	auto result = Position();
	const auto document = Current().audio();
	const auto frequency = std::max(state.frequency, 1);
	result.full = (state.length > 0)
		? crl::time(state.length * 1000 / frequency)
		: document
		? document->duration()
		: 0;
	result.now = std::clamp(
		crl::time(state.position * 1000 / frequency),
		crl::time(0),
		std::max(result.full, crl::time(0)));
	result.progress = result.full
		? (result.now / double(result.full))
		: 0.;
	return result;
}

void DrawLine(
		QPainter &p,
		QRect area,
		double progress,
		const QColor &color) {
	p.save();
	p.setRenderHint(QPainter::Antialiasing);
	p.setPen(Qt::NoPen);
	auto back = color;
	back.setAlphaF(0.22);
	const auto radius = area.height() / 2.;
	p.setBrush(back);
	p.drawRoundedRect(area, radius, radius);
	const auto wide = area.width() * std::clamp(progress, 0., 1.);
	if (wide >= 1.) {
		p.setBrush(color);
		p.drawRoundedRect(
			QRectF(area.x(), area.y(), std::max(wide, radius * 2), area.height()),
			radius,
			radius);
	}
	p.restore();
}

// Pauses the music after the chosen time.
struct SleepTimer {
	std::unique_ptr<base::Timer> timer;
	int minutes = 0;
};

[[nodiscard]] SleepTimer &SleepState() {
	static auto Result = SleepTimer();
	return Result;
}

void NextSleep() {
	auto &state = SleepState();
	state.minutes = (state.minutes == 0)
		? 15
		: (state.minutes == 15)
		? 30
		: (state.minutes == 30)
		? 60
		: 0;
	if (!state.timer) {
		state.timer = std::make_unique<base::Timer>([] {
			SleepState().minutes = 0;
			if (Playing()) {
				Player()->pause(kSong);
			}
		});
	}
	if (state.minutes) {
		state.timer->callOnce(state.minutes * 60 * crl::time(1000));
	} else {
		state.timer->cancel();
	}
}

class Bar final : public Ui::RpWidget {
public:
	Bar(
		not_null<QWidget*> parent,
		not_null<Window::SessionController*> controller,
		Fn<void()> changed);

protected:
	void paintEvent(QPaintEvent *e) override;
	void mousePressEvent(QMouseEvent *e) override;
	void mouseReleaseEvent(QMouseEvent *e) override;
	void mouseMoveEvent(QMouseEvent *e) override;

private:
	void refresh();
	[[nodiscard]] QRect capsule() const;
	[[nodiscard]] QRect playButton() const;
	[[nodiscard]] QRect nextButton() const;

	const not_null<Window::SessionController*> _controller;
	const Fn<void()> _changed;
	AudioMsgId _shown;
	Cover _cover;
	QPoint _pressed;
	bool _down = false;

};

Bar::Bar(
	not_null<QWidget*> parent,
	not_null<Window::SessionController*> controller,
	Fn<void()> changed)
: RpWidget(parent)
, _controller(controller)
, _changed(std::move(changed)) {
	resize(width(), Px(62) + 2 * Ui::Sand::Gap());
	setCursor(style::cur_pointer);
	setAccessibleName(Word("Player", "Плеер"));
	hide();
	rpl::merge(
		Player()->updatedNotifier() | rpl::to_empty,
		Player()->trackChanged() | rpl::to_empty,
		Player()->tracksFinished() | rpl::to_empty,
		Player()->stops(kSong)
	) | rpl::on_next([=] {
		refresh();
	}, lifetime());
	controller->session().downloaderTaskFinished(
	) | rpl::on_next([=] {
		if (_cover.refresh()) {
			update();
		}
	}, lifetime());
	refresh();
}

void Bar::refresh() {
	const auto now = Current();
	const auto document = now.audio();
	const auto state = Player()->getState(kSong).state;
	const auto visible = document
		&& (&document->session() == &_controller->session())
		&& !Media::Player::IsStopped(state);
	if (visible && _shown != now) {
		_shown = now;
		_cover.set(document, now.contextId());
	}
	if (visible == isHidden()) {
		setVisible(visible);
		Shortcuts::ToggleMediaShortcuts(visible);
		_changed();
	}
	update();
}

QRect Bar::capsule() const {
	// The round corner of the panel covers a part of the bottom.
	const auto skip = Px(6);
	return QRect(
		skip,
		Px(2),
		width() - 2 * skip - Ui::Sand::Gap(),
		Px(58));
}

QRect Bar::nextButton() const {
	const auto area = capsule(), size = QRect(0, 0, Px(34), Px(34));
	return QRect(
		area.x() + area.width() - Px(7) - size.width(),
		area.y() + (area.height() - size.height()) / 2,
		size.width(),
		size.height());
}

QRect Bar::playButton() const {
	return nextButton().translated(-Px(38), 0);
}

void Bar::paintEvent(QPaintEvent *e) {
	const auto document = _shown.audio();
	if (!document) {
		return;
	}
	auto p = QPainter(this);
	p.setRenderHint(QPainter::Antialiasing);
	const auto area = capsule();
	Ui::Sand::PaintPanel(p, area, Ui::Sand::Panel());
	const auto photo = QRect(
		area.x() + Px(7),
		area.y() + (area.height() - Px(44)) / 2,
		Px(44),
		Px(44));
	const auto fg = Ui::Sand::Fg();
	if (area.width() < Px(130)) {
		_cover.paintRound(p, QRect(
			(width() - photo.width()) / 2,
			photo.y(),
			photo.width(),
			photo.height()));
		return;
	}
	_cover.paintRound(p, photo);
	const auto names = NamesFor(document);
	const auto left = photo.x() + photo.width() + Px(10);
	const auto wide = playButton().x() - Px(8) - left;
	p.setPen(fg);
	p.setFont(Font(13, true));
	p.drawText(
		QRect(left, area.y() + Px(9), wide, Px(19)),
		Qt::AlignLeft | Qt::AlignVCenter,
		p.fontMetrics().elidedText(names.title, Qt::ElideRight, wide));
	p.setPen(Ui::Sand::Sub());
	p.setFont(Font(12));
	p.drawText(
		QRect(left, area.y() + Px(28), wide, Px(17)),
		Qt::AlignLeft | Qt::AlignVCenter,
		p.fontMetrics().elidedText(names.performer, Qt::ElideRight, wide));
	const auto play = playButton(), next = nextButton();
	Ui::Sand::PaintCircle(p, play, Ui::Sand::Accent());
	const auto inner = [](QRect button) {
		const auto skip = button.width() * 0.22;
		return QRectF(button).marginsRemoved({ skip, skip, skip, skip });
	};
	PaintSign(
		p,
		inner(play),
		Playing() ? Sign::Pause : Sign::Play,
		Ui::Sand::OnAccent());
	PaintSign(p, inner(next), Sign::Next, fg);
	DrawLine(
		p,
		QRect(left, area.y() + area.height() - Px(8), wide, Px(2)),
		CurrentPosition().progress,
		fg);
}

void Bar::mousePressEvent(QMouseEvent *e) {
	if (e->button() == Qt::LeftButton) {
		_down = true;
		_pressed = e->pos();
	}
}

void Bar::mouseMoveEvent(QMouseEvent *e) {
}

void Bar::mouseReleaseEvent(QMouseEvent *e) {
	if (e->button() == Qt::RightButton) {
		Player()->stopAndClose();
		return;
	} else if (!base::take(_down)) {
		return;
	}
	const auto moved = e->pos().x() - _pressed.x();
	if (std::abs(moved) > Px(46)) {
		// The capsule is swiped as on a phone.
		(moved < 0) ? Player()->next(kSong) : Player()->previous(kSong);
	} else if (capsule().width() >= Px(130)
		&& playButton().contains(e->pos())) {
		Player()->playPause(kSong);
	} else if (capsule().width() >= Px(130)
		&& nextButton().contains(e->pos())) {
		Player()->next(kSong);
	} else if (rect().contains(e->pos())) {
		Show(_controller);
	}
}

class Panel final : public Ui::RpWidget {
public:
	Panel(
		QWidget *parent,
		not_null<Window::SessionController*> controller,
		bool mine);

	void hideAnimated();

protected:
	void paintEvent(QPaintEvent *e) override;
	void mousePressEvent(QMouseEvent *e) override;
	void mouseMoveEvent(QMouseEvent *e) override;
	void mouseReleaseEvent(QMouseEvent *e) override;
	void wheelEvent(QWheelEvent *e) override;
	void keyPressEvent(QKeyEvent *e) override;

private:
	enum class Zone {
		None,
		Outside,
		Card,
		Close,
		Side,
		Title,
		Add,
		Seek,
		Shuffle,
		Previous,
		Play,
		Next,
		Repeat,
		TabQueue,
		TabMine,
		TabChat,
		Row,
		Volume,
		Speed,
		Timer,
	};
	struct Track {
		HistoryItem *item = nullptr;
		DocumentData *document = nullptr;
		FullMsgId id;
		std::shared_ptr<Cover> cover;
	};

	[[nodiscard]] bool wide() const;
	[[nodiscard]] QRect card() const;
	[[nodiscard]] QRect side() const;
	[[nodiscard]] QRect list() const;
	[[nodiscard]] QRect zone(Zone zone) const;
	[[nodiscard]] Zone find(QPoint point) const;
	[[nodiscard]] int rowAt(QPoint point) const;
	[[nodiscard]] QColor buttonBg() const;
	void refreshTracks();
	void refreshCurrent();
	void press(Zone zone, QPoint point);
	void drag(Zone zone, QPoint point);
	void paintCard(QPainter &p);
	void paintSide(QPainter &p);
	void paintList(QPainter &p);
	void clampScroll();

	const not_null<Window::SessionController*> _controller;
	bool _mine = false;
	bool _open = true;
	std::vector<Track> _tracks;
	AudioMsgId _shown;
	Cover _cover;
	QColor _tint;
	int _scroll = 0;
	Zone _pressed = Zone::None;
	Zone _over = Zone::None;
	int _overRow = -1;
	double _seeking = -1.;
	double _angle = 0.;
	QElapsedTimer _clock;
	qint64 _last = 0;
	base::Timer _timer;
	Ui::Animations::Simple _appear;
	bool _hiding = false;

};

Panel::Panel(
	QWidget *parent,
	not_null<Window::SessionController*> controller,
	bool mine)
: RpWidget(parent)
, _controller(controller)
, _mine(mine || !Current().audio()) {
	setFocusPolicy(Qt::StrongFocus);
	setMouseTracking(true);
	setAccessibleName(Word("Player", "Плеер"));
	static_cast<Ui::RpWidget*>(parent)->sizeValue(
	) | rpl::on_next([=](QSize size) {
		setGeometry(QRect(QPoint(), size));
	}, lifetime());

	rpl::merge(
		Player()->trackChanged() | rpl::to_empty,
		Player()->stops(kSong),
		Player()->playlistChanges(kSong)
	) | rpl::on_next([=] {
		refreshCurrent();
		refreshTracks();
	}, lifetime());
	auto &music = controller->session().data().savedMusic();
	music.changed() | rpl::on_next([=] {
		refreshTracks();
	}, lifetime());
	controller->session().downloaderTaskFinished(
	) | rpl::on_next([=] {
		if (_cover.refresh()) {
			_tint = _cover.tint();
		}
		for (const auto &track : _tracks) {
			track.cover->refresh();
		}
		update();
	}, lifetime());
	controller->session().data().itemRemoved(
	) | rpl::on_next([=](not_null<const HistoryItem*> item) {
		if (ranges::contains(_tracks, item.get(), &Track::item)) {
			crl::on_main(this, [=] { refreshTracks(); });
			_tracks.clear();
		}
	}, lifetime());
	music.loadIds();
	music.loadMore(controller->session().userPeerId());

	refreshCurrent();
	refreshTracks();
	_clock.start();
	_timer.setCallback([=] {
		const auto now = _clock.elapsed();
		const auto passed = std::min(now - _last, qint64(100)) / 1000.;
		_last = now;
		if (Playing()) {
			_angle += passed * 0.42;
			update(card());
		}
	});
	_timer.callEach(Ui::Sand::Weak() ? 40 : 16);
	show();
	raise();
	setFocus();
	_appear.start(
		[=] { update(); },
		0.,
		1.,
		240,
		anim::easeOutCirc);
}

bool Panel::wide() const {
	return _open && (width() >= Px(730));
}

QRect Panel::card() const {
	const auto w = wide() ? Px(700) : Px(344);
	const auto h = std::min(Px(470), height() - Px(16));
	return QRect((width() - w) / 2, (height() - h) / 2, w, h);
}

QRect Panel::side() const {
	const auto area = card();
	const auto skip = Px(10);
	return QRect(
		area.x() + Px(352),
		area.y() + skip,
		area.width() - Px(352) - skip,
		area.height() - 2 * skip);
}

QRect Panel::list() const {
	return side().marginsRemoved({ Px(8), Px(50), Px(8), Px(48) });
}

QRect Panel::zone(Zone zone) const {
	const auto area = card();
	const auto at = [&](int x, int y, int w, int h) {
		return QRect(area.x() + Px(x), area.y() + Px(y), Px(w), Px(h));
	};
	const auto bottom = area.height() - Px(470);
	const auto low = [&](int x, int y, int w, int h) {
		return at(x, y, w, h).translated(0, bottom);
	};
	const auto right = side();
	const auto tab = [&](int index) {
		const auto wide = (right.width() - Px(28)) / 3;
		return QRect(
			right.x() + Px(10) + index * (wide + Px(4)),
			right.y() + Px(10),
			wide,
			Px(32));
	};
	switch (zone) {
	case Zone::Close: return at(14, 14, 40, 40);
	case Zone::Side: return at(290, 14, 40, 40);
	case Zone::Title: return low(26, 288, 254, 52);
	case Zone::Add: return low(290, 294, 40, 40);
	case Zone::Seek: return low(26, 344, 304, 18);
	case Zone::Shuffle: return low(20, 401, 40, 40);
	case Zone::Previous: return low(80, 397, 48, 48);
	case Zone::Play: return low(149, 392, 58, 58);
	case Zone::Next: return low(228, 397, 48, 48);
	case Zone::Repeat: return low(296, 401, 40, 40);
	case Zone::TabQueue: return tab(0);
	case Zone::TabMine: return tab(1);
	case Zone::TabChat: return tab(2);
	case Zone::Volume: return QRect(
		right.x() + Px(42),
		right.y() + right.height() - Px(42),
		right.width() - Px(42) - Px(172),
		Px(32));
	case Zone::Speed: return QRect(
		right.x() + right.width() - Px(160),
		right.y() + right.height() - Px(42),
		Px(46),
		Px(32));
	case Zone::Timer: return QRect(
		right.x() + right.width() - Px(108),
		right.y() + right.height() - Px(42),
		Px(98),
		Px(32));
	case Zone::Row: return list();
	case Zone::Card: return area;
	case Zone::None:
	case Zone::Outside: break;
	}
	return QRect();
}

Panel::Zone Panel::find(QPoint point) const {
	if (!card().contains(point)) {
		return Zone::Outside;
	}
	for (const auto one : {
		Zone::Close,
		Zone::Side,
		Zone::Title,
		Zone::Add,
		Zone::Seek,
		Zone::Shuffle,
		Zone::Previous,
		Zone::Play,
		Zone::Next,
		Zone::Repeat }) {
		if (zone(one).contains(point)) {
			return one;
		}
	}
	if (wide()) {
		for (const auto one : {
			Zone::TabQueue,
			Zone::TabMine,
			Zone::TabChat,
			Zone::Volume,
			Zone::Speed,
			Zone::Timer,
			Zone::Row }) {
			if (zone(one).contains(point)) {
				return one;
			}
		}
	}
	return Zone::Card;
}

int Panel::rowAt(QPoint point) const {
	const auto area = list();
	if (!wide() || !area.contains(point)) {
		return -1;
	}
	const auto index = (point.y() - area.y() + _scroll) / Px(56);
	return (index >= 0 && index < int(_tracks.size())) ? index : -1;
}

QColor Panel::buttonBg() const {
	return _tint.isValid()
		? Ui::Sand::Blend(Ui::Sand::Bg(), _tint, 0.34)
		: Ui::Sand::Panel();
}

void Panel::refreshCurrent() {
	const auto now = Current();
	const auto document = now.audio();
	const auto own = document
		&& (&document->session() == &_controller->session());
	_shown = own ? now : AudioMsgId();
	_cover.set(own ? document : nullptr, now.contextId());
	_tint = _cover.tint();
	update();
}

void Panel::refreshTracks() {
	auto was = base::take(_tracks);
	const auto push = [&](HistoryItem *item) {
		const auto media = item ? item->media() : nullptr;
		const auto document = media ? media->document() : nullptr;
		if (!document || !document->isSong()) {
			return;
		}
		auto cover = std::shared_ptr<Cover>();
		for (const auto &old : was) {
			if (old.document == document) {
				cover = old.cover;
				break;
			}
		}
		if (!cover) {
			cover = std::make_shared<Cover>();
			cover->set(document, item->fullId());
		}
		_tracks.push_back({ item, document, item->fullId(), cover });
	};
	if (_mine) {
		const auto self = _controller->session().userPeerId();
		auto &music = _controller->session().data().savedMusic();
		for (const auto &item : music.list(self)) {
			push(item);
		}
	} else if (_shown.audio()) {
		for (const auto &item : Player()->sandQueue()) {
			push(item);
		}
	}
	clampScroll();
	update();
}

void Panel::clampScroll() {
	const auto full = int(_tracks.size()) * Px(56);
	_scroll = std::clamp(_scroll, 0, std::max(full - list().height(), 0));
}

void Panel::paintEvent(QPaintEvent *e) {
	const auto shown = _appear.value(_hiding ? 0. : 1.);
	if (_hiding && !_appear.animating()) {
		return;
	}
	auto p = QPainter(this);
	p.setRenderHint(QPainter::Antialiasing);
	p.fillRect(e->rect(), QColor(0, 0, 0, int(150 * shown)));
	const auto area = card();
	if (shown < 1.) {
		const auto center = QRectF(area).center();
		const auto scale = 0.92 + 0.08 * shown;
		p.setOpacity(shown);
		p.translate(center);
		p.scale(scale, scale);
		p.translate(-center);
	}
	paintCard(p);
	if (wide()) {
		paintSide(p);
	}
}

void Panel::paintCard(QPainter &p) {
	const auto area = card();
	const auto fg = Ui::Sand::Fg();
	auto dim = fg;
	dim.setAlphaF(0.62);

	auto path = QPainterPath();
	path.addRoundedRect(area, Px(34), Px(34));
	p.save();
	if (_tint.isValid()) {
		auto gradient = Ui::Sand::TintGradient(_tint, area.height());
		gradient.setStart(0, area.y());
		gradient.setFinalStop(0, area.y() + area.height());
		p.fillPath(path, gradient);
	} else {
		p.fillPath(path, Ui::Sand::Blend(
			Ui::Sand::Bg(),
			Ui::Sand::Panel(),
			0.6));
	}
	p.setClipPath(path, Qt::IntersectClip);
	const auto figure = QRect(
		area.x() + Px(12),
		area.y() + Px(34),
		Px(320),
		std::min(Px(246), area.height() - Px(224)));
	Ui::Sand::PaintSpin(
		p,
		figure,
		_cover.form(),
		_angle,
		_tint.isValid() ? Ui::Sand::Blend(_tint, fg, 0.45) : fg);
	p.restore();

	auto pen = QPen(_tint.isValid()
		? Ui::Sand::Blend(Ui::Sand::Bg(), _tint, 0.4)
		: Ui::Sand::Hover());
	p.setPen(pen);
	p.setBrush(Qt::NoBrush);
	p.drawPath(path);

	const auto sign = [&](Zone what, Sign shape, double skip, QColor color) {
		const auto button = QRectF(zone(what));
		const auto cut = button.width() * skip;
		PaintSign(
			p,
			button.marginsRemoved({ cut, cut, cut, cut }),
			shape,
			color,
			(_over == what) ? 1. : 0.92);
	};
	Ui::Sand::PaintCircle(p, zone(Zone::Close), buttonBg());
	sign(Zone::Close, Sign::Down, 0.26, fg);
	if (width() >= Px(730)) {
		Ui::Sand::PaintCircle(
			p,
			zone(Zone::Side),
			_open ? buttonBg() : Ui::Sand::Accent());
		sign(
			Zone::Side,
			Sign::List,
			0.26,
			_open ? fg : Ui::Sand::OnAccent());
	}

	const auto document = _shown.audio();
	const auto names = document
		? NamesFor(document)
		: Names{
			Word("Nothing plays", "Ничего не играет"),
			Word("Choose a track", "Выбери трек") };
	const auto title = zone(Zone::Title);
	p.setPen(fg);
	p.setFont(Font(20, true));
	p.drawText(
		QRect(title.x(), title.y(), title.width(), Px(29)),
		Qt::AlignLeft | Qt::AlignVCenter,
		p.fontMetrics().elidedText(
			names.title,
			Qt::ElideRight,
			title.width()));
	p.setPen(dim);
	p.setFont(Font(13));
	p.drawText(
		QRect(title.x(), title.y() + Px(29), title.width(), Px(20)),
		Qt::AlignLeft | Qt::AlignVCenter,
		p.fontMetrics().elidedText(
			names.performer,
			Qt::ElideRight,
			title.width()));

	if (document) {
		const auto saved = _controller->session().data().savedMusic().has(
			document);
		Ui::Sand::PaintCircle(
			p,
			zone(Zone::Add),
			saved ? Ui::Sand::Accent() : buttonBg());
		sign(
			Zone::Add,
			saved ? Sign::Check : Sign::Plus,
			0.26,
			saved ? Ui::Sand::OnAccent() : fg);
	}

	const auto position = CurrentPosition();
	const auto progress = (_seeking >= 0.) ? _seeking : position.progress;
	const auto seek = zone(Zone::Seek);
	DrawLine(
		p,
		QRect(seek.x(), seek.y() + Px(7), seek.width(), Px(4)),
		progress,
		fg);
	p.setPen(dim);
	p.setFont(Font(12));
	const auto times = QRect(
		seek.x(),
		seek.y() + seek.height(),
		seek.width(),
		Px(18));
	p.drawText(times, Qt::AlignLeft | Qt::AlignVCenter, Ui::FormatDurationText(
		crl::time(progress * position.full) / 1000));
	p.drawText(times, Qt::AlignRight | Qt::AlignVCenter, Ui::FormatDurationText(
		position.full / 1000));

	const auto &settings = Core::App().settings();
	const auto shuffle = (settings.playerOrderMode()
		== Media::OrderMode::Shuffle);
	const auto repeat = settings.playerRepeatMode();
	sign(Zone::Shuffle, Sign::Shuffle, 0.24, shuffle ? fg : dim);
	sign(
		Zone::Repeat,
		Sign::Repeat,
		0.24,
		(repeat == Media::RepeatMode::None) ? dim : fg);
	const auto dot = [&](Zone what) {
		const auto button = zone(what);
		const auto size = Px(4);
		Ui::Sand::PaintCircle(p, QRect(
			button.x() + (button.width() - size) / 2,
			button.y() + button.height() - size,
			size,
			size), fg);
	};
	if (shuffle) {
		dot(Zone::Shuffle);
	}
	if (repeat == Media::RepeatMode::All) {
		dot(Zone::Repeat);
	} else if (repeat == Media::RepeatMode::One) {
		p.setPen(fg);
		p.setFont(Font(9, true));
		p.drawText(zone(Zone::Repeat), Qt::AlignCenter, u"1"_q);
	}
	sign(Zone::Previous, Sign::Previous, 0.22, fg);
	sign(Zone::Next, Sign::Next, 0.22, fg);
	Ui::Sand::PaintCircle(p, zone(Zone::Play), Ui::Sand::Accent());
	sign(
		Zone::Play,
		Playing() ? Sign::Pause : Sign::Play,
		0.26,
		Ui::Sand::OnAccent());
}

void Panel::paintSide(QPainter &p) {
	const auto area = side();
	const auto fg = Ui::Sand::Fg();
	Ui::Sand::PaintPanel(
		p,
		area,
		_tint.isValid()
			? (Ui::Sand::Bg().lightness() > 128
				? QColor(255, 255, 255, 110)
				: QColor(0, 0, 0, 86))
			: Ui::Sand::Panel(),
		Px(25));
	const auto pill = [&](Zone what, const QString &text, bool active) {
		const auto button = zone(what);
		Ui::Sand::PaintPanel(
			p,
			button,
			active
				? Ui::Sand::Accent()
				: _tint.isValid()
				? buttonBg()
				: Ui::Sand::Hover());
		p.setPen(active ? Ui::Sand::OnAccent() : fg);
		p.setFont(Font(12, true));
		p.drawText(
			button,
			Qt::AlignCenter,
			p.fontMetrics().elidedText(
				text,
				Qt::ElideRight,
				button.width() - Px(8)));
	};
	pill(Zone::TabQueue, Word("Queue", "Очередь"), !_mine);
	pill(Zone::TabMine, Word("My music", "Моя музыка"), _mine);
	pill(Zone::TabChat, Word("From the chat", "Из чата"), false);
	paintList(p);

	const auto &settings = Core::App().settings();
	const auto volume = zone(Zone::Volume);
	PaintSign(
		p,
		QRectF(volume.x() - Px(28), volume.y() + Px(7), Px(18), Px(18)),
		Sign::Volume,
		fg,
		0.7);
	DrawLine(
		p,
		QRect(
			volume.x(),
			volume.y() + (volume.height() - Px(5)) / 2,
			volume.width(),
			Px(5)),
		settings.songVolume(),
		fg);
	const auto speed = settings.audioPlaybackSpeed();
	pill(
		Zone::Speed,
		QString::number(speed, 'g', 3) + QString::fromUtf8("×"),
		false);
	const auto minutes = SleepState().minutes;
	pill(
		Zone::Timer,
		(minutes
			? Word("%1 min", "%1 мин").arg(minutes)
			: Word("Sleep timer", "Таймер сна")),
		minutes > 0);
}

void Panel::paintList(QPainter &p) {
	const auto area = list();
	const auto fg = Ui::Sand::Fg();
	auto dim = fg;
	dim.setAlphaF(0.62);
	if (_tracks.empty()) {
		p.setPen(dim);
		p.setFont(Font(13));
		p.drawText(
			area.marginsRemoved({ Px(14), 0, Px(14), 0 }),
			Qt::AlignCenter | Qt::TextWordWrap,
			_mine
				? Word(
					"Press the plus on a track and it will be here.",
					"Нажми плюс на треке, и он появится здесь.")
				: Word("The queue is empty.", "Очередь пустая."));
		return;
	}
	p.save();
	p.setClipRect(area, Qt::IntersectClip);
	const auto step = Px(56);
	const auto from = _scroll / step;
	const auto till = std::min(
		(_scroll + area.height()) / step + 1,
		int(_tracks.size()));
	for (auto i = from; i < till; ++i) {
		const auto &track = _tracks[i];
		const auto row = QRect(
			area.x(),
			area.y() + i * step - _scroll,
			area.width(),
			step);
		const auto active = (track.document == _shown.audio());
		if (active || i == _overRow) {
			auto back = fg;
			back.setAlphaF(active ? 0.13 : 0.07);
			Ui::Sand::PaintPanel(p, row, back, Px(18));
		}
		const auto photo = QRect(
			row.x() + Px(6),
			row.y() + (step - Px(44)) / 2,
			Px(44),
			Px(44));
		track.cover->paintRound(p, photo);
		if (track.cover->has() && (active || i == _overRow)) {
			Ui::Sand::PaintCircle(p, photo, QColor(0, 0, 0, 96));
		}
		if (active || i == _overRow) {
			const auto cut = photo.width() * 0.28;
			PaintSign(
				p,
				QRectF(photo).marginsRemoved({ cut, cut, cut, cut }),
				(active && Playing()) ? Sign::Pause : Sign::Play,
				track.cover->has() ? QColor(255, 255, 255) : fg);
		}
		const auto names = NamesFor(track.document);
		const auto left = photo.x() + photo.width() + Px(10);
		p.setFont(Font(12));
		const auto time = DurationText(track.document);
		const auto timeWidth = p.fontMetrics().horizontalAdvance(time);
		const auto right = row.x() + row.width() - Px(12);
		p.setPen(dim);
		p.drawText(
			QRect(right - timeWidth, row.y(), timeWidth + 1, step),
			Qt::AlignLeft | Qt::AlignVCenter,
			time);
		const auto wide = right - timeWidth - Px(10) - left;
		p.drawText(
			QRect(left, row.y() + Px(29), wide, Px(17)),
			Qt::AlignLeft | Qt::AlignVCenter,
			p.fontMetrics().elidedText(
				names.performer,
				Qt::ElideRight,
				wide));
		p.setPen(fg);
		p.setFont(Font(13, true));
		p.drawText(
			QRect(left, row.y() + Px(10), wide, Px(19)),
			Qt::AlignLeft | Qt::AlignVCenter,
			p.fontMetrics().elidedText(names.title, Qt::ElideRight, wide));
	}
	p.restore();
}

void Panel::press(Zone what, QPoint point) {
	auto &settings = Core::App().settings();
	const auto document = _shown.audio();
	switch (what) {
	case Zone::Outside:
	case Zone::Close: hideAnimated(); break;
	case Zone::Side: _open = !_open; break;
	case Zone::Title: {
		const auto item = document
			? _controller->session().data().message(_shown.contextId())
			: nullptr;
		if (item && item->isRegular()) {
			const auto id = item->fullId();
			hideAnimated();
			crl::on_main(_controller, [=, controller = _controller] {
				if (const auto item = controller->session().data().message(
						id)) {
					controller->showMessage(item);
				}
			});
		}
	} break;
	case Zone::Add: if (document) {
		auto &music = _controller->session().data().savedMusic();
		if (music.has(document)) {
			music.remove(document);
		} else {
			music.save(document, _shown.contextId());
			_controller->showToast(Word(
				"Added to your music. It is seen in your profile.",
				"Добавил в «Мою музыку». Она видна в твоём профиле."));
		}
	} break;
	case Zone::Shuffle: {
		settings.setPlayerOrderMode(
			(settings.playerOrderMode() == Media::OrderMode::Shuffle)
				? Media::OrderMode::Default
				: Media::OrderMode::Shuffle);
		Core::App().saveSettingsDelayed();
	} break;
	case Zone::Repeat: {
		using Mode = Media::RepeatMode;
		const auto mode = settings.playerRepeatMode();
		settings.setPlayerRepeatMode((mode == Mode::None)
			? Mode::All
			: (mode == Mode::All)
			? Mode::One
			: Mode::None);
		Core::App().saveSettingsDelayed();
	} break;
	case Zone::Previous: Player()->previous(kSong); break;
	case Zone::Next: Player()->next(kSong); break;
	case Zone::Play: {
		if (document) {
			Player()->playPause(kSong);
		} else if (!_tracks.empty()) {
			const auto &track = _tracks.front();
			Player()->play(AudioMsgId(track.document, track.id));
		}
	} break;
	case Zone::TabQueue:
	case Zone::TabMine: {
		_mine = (what == Zone::TabMine);
		_scroll = 0;
		refreshTracks();
	} break;
	case Zone::TabChat: {
		const auto item = document
			? _controller->session().data().message(_shown.contextId())
			: nullptr;
		const auto peer = (item && item->isRegular())
			? item->history()->peer.get()
			: _controller->activeChatCurrent().peer();
		if (peer) {
			hideAnimated();
			crl::on_main(_controller, [=, controller = _controller] {
				controller->showSection(std::make_shared<Info::Memento>(
					not_null<PeerData*>(peer),
					Info::Section(Storage::SharedMediaType::MusicFile)));
			});
		}
	} break;
	case Zone::Row: {
		const auto index = rowAt(point);
		if (index >= 0) {
			const auto track = _tracks[index];
			if (track.document == document) {
				Player()->playPause(kSong);
			} else {
				Player()->play(AudioMsgId(track.document, track.id));
			}
		}
	} break;
	case Zone::Speed: {
		const auto now = settings.audioPlaybackSpeed();
		const auto next = (now < 0.99)
			? 1.
			: (now < 1.2)
			? 1.25
			: (now < 1.45)
			? 1.5
			: (now < 1.9)
			? 2.
			: 0.75;
		settings.setAudioPlaybackSpeed(next);
		Player()->updatePlaybackSpeed();
		Core::App().saveSettingsDelayed();
	} break;
	case Zone::Timer: NextSleep(); break;
	default: break;
	}
	update();
}

void Panel::drag(Zone what, QPoint point) {
	const auto area = zone(what);
	const auto part = std::clamp(
		(point.x() - area.x()) / double(std::max(area.width(), 1)),
		0.,
		1.);
	if (what == Zone::Seek && _shown.audio()) {
		if (_seeking < 0.) {
			Player()->startSeeking(kSong);
		}
		_seeking = part;
		Player()->updateSeeking(kSong, part);
	} else if (what == Zone::Volume) {
		Core::App().settings().setSongVolume(part);
		if (part > 0.) {
			Core::App().settings().setRememberedSongVolume(part);
		}
		Media::Player::mixer()->setSongVolume(part);
		Core::App().saveSettingsDelayed();
	}
	update();
}

void Panel::mousePressEvent(QMouseEvent *e) {
	if (e->button() != Qt::LeftButton || _hiding) {
		return;
	}
	_pressed = find(e->pos());
	drag(_pressed, e->pos());
}

void Panel::mouseMoveEvent(QMouseEvent *e) {
	if (_pressed == Zone::Seek || _pressed == Zone::Volume) {
		drag(_pressed, e->pos());
		return;
	}
	const auto over = find(e->pos());
	const auto row = rowAt(e->pos());
	if (_over != over || _overRow != row) {
		_over = over;
		_overRow = row;
		setCursor((over == Zone::Outside
			|| over == Zone::Card
			|| (over == Zone::Row && row < 0))
			? style::cur_default
			: style::cur_pointer);
		update(card());
	}
}

void Panel::mouseReleaseEvent(QMouseEvent *e) {
	const auto pressed = base::take(_pressed);
	if (pressed == Zone::None || e->button() != Qt::LeftButton) {
		return;
	} else if (pressed == Zone::Seek) {
		if (_seeking >= 0.) {
			Player()->finishSeeking(kSong, base::take(_seeking));
		}
		_seeking = -1.;
		update();
	} else if (pressed != Zone::Volume && find(e->pos()) == pressed) {
		press(pressed, e->pos());
	}
}

void Panel::wheelEvent(QWheelEvent *e) {
	if (wide() && side().contains(e->position().toPoint())) {
		const auto delta = e->pixelDelta().y()
			? e->pixelDelta().y()
			: (e->angleDelta().y() / 2);
		_scroll -= delta;
		const auto was = _scroll;
		clampScroll();
		if (_mine && was > _scroll) {
			_controller->session().data().savedMusic().loadMore(
				_controller->session().userPeerId());
		}
		_overRow = rowAt(e->position().toPoint());
		update(side());
	}
	e->accept();
}

void Panel::keyPressEvent(QKeyEvent *e) {
	if (e->key() == Qt::Key_Escape) {
		hideAnimated();
	} else if (e->key() == Qt::Key_Space) {
		press(Zone::Play, QPoint());
	} else if (e->key() == Qt::Key_Left) {
		press(Zone::Previous, QPoint());
	} else if (e->key() == Qt::Key_Right) {
		press(Zone::Next, QPoint());
	}
}

void Panel::hideAnimated() {
	if (_hiding) {
		return;
	}
	_hiding = true;
	_timer.cancel();
	if (hasFocus()) {
		_controller->widget()->setInnerFocus();
	}
	_appear.start([=] {
		update();
		if (!_appear.animating()) {
			hide();
			deleteLater();
		}
	}, 1., 0., 160, anim::easeOutCirc);
}

class MiniCoverView final : public MiniCover {
public:
	MiniCoverView(not_null<QWidget*> widget, not_null<DocumentData*> document)
	: _document(document) {
		_cover.set(document, FullMsgId());
		const auto weak = QPointer<QWidget>(widget.get());
		rpl::merge(
			document->session().downloaderTaskFinished() | rpl::to_empty,
			Player()->updatedNotifier() | rpl::to_empty,
			Player()->trackChanged() | rpl::to_empty
		) | rpl::on_next([=] {
			_cover.refresh();
			if (weak) {
				weak->update();
			}
		}, _lifetime);
	}

	void paint(QPainter &p, QRect area, const QColor &line) override {
		const auto width = std::max(area.width() / 14., 1.5);
		const auto ring = QRectF(area).marginsRemoved(
			{ width / 2., width / 2., width / 2., width / 2. });
		p.save();
		p.setRenderHint(QPainter::Antialiasing);
		auto back = line;
		back.setAlphaF(0.24);
		p.setBrush(Qt::NoBrush);
		p.setPen(QPen(back, width));
		p.drawEllipse(ring);
		const auto active = (Current().audio() == _document.get());
		if (active) {
			p.setPen(QPen(line, width, Qt::SolidLine, Qt::RoundCap));
			p.drawArc(
				ring,
				90 * 16,
				-int(360 * 16 * CurrentPosition().progress));
		}
		p.restore();
		const auto skip = int(std::ceil(width * 1.7));
		const auto photo = area.marginsRemoved({ skip, skip, skip, skip });
		_cover.paintRound(p, photo);
		if (_cover.has()) {
			Ui::Sand::PaintCircle(p, photo, QColor(0, 0, 0, 90));
			const auto cut = photo.width() * 0.2;
			PaintSign(
				p,
				QRectF(photo).marginsRemoved({ cut, cut, cut, cut }),
				(active && Playing()) ? Sign::Pause : Sign::Play,
				QColor(255, 255, 255));
		}
	}

private:
	const not_null<DocumentData*> _document;
	Cover _cover;
	rpl::lifetime _lifetime;

};

} // namespace

std::shared_ptr<MiniCover> CreateMiniCover(
		not_null<QWidget*> widget,
		not_null<DocumentData*> document) {
	return std::make_shared<MiniCoverView>(widget, document);
}

bool PlayFrom(
		not_null<Window::SessionController*> controller,
		not_null<UserData*> user,
		not_null<DocumentData*> document) {
	if (Current().audio() == document.get()) {
		if (!Playing()) {
			Player()->playPause(kSong);
		}
		Show(controller);
		return true;
	}
	auto &music = user->owner().savedMusic();
	for (const auto &item : music.list(user->id)) {
		const auto media = item->media();
		if (media && media->document() == document.get()) {
			Player()->play(AudioMsgId(document, item->fullId()));
			Show(controller);
			return true;
		}
	}
	music.loadMore(user->id);
	return false;
}

base::unique_qptr<Ui::RpWidget> CreateBar(
		not_null<QWidget*> parent,
		not_null<Window::SessionController*> controller,
		Fn<void()> changed) {
	return base::make_unique_q<Bar>(parent, controller, std::move(changed));
}

void Show(not_null<Window::SessionController*> controller, bool mine) {
	static auto Shown = QPointer<Panel>();
	if (Shown) {
		Shown->hideAnimated();
	}
	const auto body = controller->widget()->bodyWidget();
	Shown = Ui::CreateChild<Panel>(body, controller, mine);
	controller->lifetime().add([panel = QPointer<Panel>(Shown)] {
		delete panel.data();
	});
}

} // namespace SandPlayer
