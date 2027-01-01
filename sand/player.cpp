/*
Sandgram: the player of music. By woyd (@alacud).
License: GPL-3.0-or-later with OpenSSL exception, same as Telegram Desktop.
*/
#include "ui/effects/sand_player.h"

#include "ui/effects/sand_liquid.h"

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
#include "apiwrap.h"
#include "base/random.h"
#include "data/data_messages.h"
#include "data/data_search_controller.h"
#include "ui/ui_utility.h"
#include "ui/widgets/fields/input_field.h"
#include "styles/style_dialogs.h"
#include "styles/style_sand.h"
#include "ui/effects/sand_soft.h"
#include "ui/effects/sand_over.h"
#include "ui/image/image.h"
#include "ui/painter.h"
#include "ui/rp_widget.h"
#include "ui/text/format_song_document_name.h"
#include "ui/text/format_values.h"
#include "ui/ui_utility.h"
#include "window/window_session_controller.h"
#include "styles/style_basic.h"

#include <QtCore/QPointer>
#include <QtGui/QKeyEvent>
#include <QtGui/QMouseEvent>
#include <QtGui/QPainterPath>
#include <QtGui/QWheelEvent>
#include <QtSvg/QSvgRenderer>

#include <map>
#include <tuple>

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
	// Parsed once, the buttons are painted many times in a second.
	static auto Cache = std::map<
		std::pair<int, QRgb>,
		std::unique_ptr<QSvgRenderer>>();
	if (Cache.size() > 160) {
		Cache.clear();
	}
	auto &renderer = Cache[{ int(sign), color.rgb() }];
	if (!renderer) {
		renderer = std::make_unique<QSvgRenderer>(u"<svg xmlns='http://www.w3.org/2000/svg'"
		" viewBox='0 0 24 24'><path d='%1' fill='%2' stroke='%3'"
		" stroke-width='%4' stroke-linecap='round'"
		" stroke-linejoin='round'/></svg>"_q
		.arg(QString::fromLatin1(Path(sign)))
		.arg(filled ? color.name() : u"none"_q)
		.arg(color.name())
		.arg(width).toLatin1());
	}
	const auto was = p.opacity();
	p.setOpacity(was * opacity * color.alphaF());
	renderer->render(&p, area);
	p.setOpacity(was);
}

// One sign turns into the other, part is from 0 to 1.
void PaintMorph(
		QPainter &p,
		QRectF area,
		Sign from,
		Sign to,
		double part,
		const QColor &color) {
	const auto one = [&](Sign sign, double value) {
		if (value <= 0.01) {
			return;
		}
		const auto cut = area.width() * (1. - value) * 0.3;
		PaintSign(
			p,
			area.marginsRemoved({ cut, cut, cut, cut }),
			sign,
			color,
			value);
	};
	one(from, 1. - part);
	one(to, part);
}

// The cover and its color.
class Cover final {
public:
	// A long list does not load all of its pictures at once, only those
	// that were really shown.
	void later(DocumentData *document, FullMsgId context) {
		_later = document;
		_context = context;
	}
	void wake() {
		if (const auto document = std::exchange(_later, nullptr)) {
			set(document, _context);
		}
	}
	void set(DocumentData *document, FullMsgId context) {
		if (_document == document) {
			refresh();
			return;
		}
		_document = document;
		_media = document ? document->createMediaView() : nullptr;
		_image = QImage();
		_scaled = QImage();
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
	void paintSquare(QPainter &p, QRect area, int radius) const {
		p.save();
		p.setRenderHint(QPainter::Antialiasing);
		p.setRenderHint(QPainter::SmoothPixmapTransform);
		if (_image.isNull()) {
			p.drawImage(area, Empty(area.size(), radius));
		} else {
			// Scaled once, the player is repainted many times.
			const auto size = area.size() * style::DevicePixelRatio();
			if (_scaled.size() != size || _radius != radius) {
				_radius = radius;
				_scaled = QImage(size, QImage::Format_ARGB32_Premultiplied);
				_scaled.fill(Qt::transparent);
				auto q = QPainter(&_scaled);
				q.setRenderHint(QPainter::Antialiasing);
				q.setPen(Qt::NoPen);
				q.setBrush(QBrush(_image.scaled(
					size,
					Qt::IgnoreAspectRatio,
					Qt::SmoothTransformation)));
				const auto round = radius * style::DevicePixelRatio();
				q.drawRoundedRect(QRect(QPoint(), size), round, round);
			}
			p.drawImage(area, _scaled);
		}
		p.restore();
	}
	[[nodiscard]] QColor tint() const {
		return _tint;
	}
	[[nodiscard]] bool has() const {
		return !_image.isNull();
	}

private:
	// The same for all the tracks without a picture.
	[[nodiscard]] static const QImage &Empty(QSize size, int radius) {
		static auto Cache = std::map<
			std::tuple<int, int, QRgb, QRgb>,
			QImage>();
		const auto bg = Ui::Sand::Panel();
		const auto fg = Ui::Sand::Fg();
		if (Cache.size() > 24) {
			Cache.clear();
		}
		auto &result = Cache[{ size.width(), radius, bg.rgb(), fg.rgb() }];
		if (result.isNull()) {
			const auto ratio = style::DevicePixelRatio();
			result = QImage(
				size * ratio,
				QImage::Format_ARGB32_Premultiplied);
			result.setDevicePixelRatio(ratio);
			result.fill(Qt::transparent);
			auto q = QPainter(&result);
			q.setRenderHint(QPainter::Antialiasing);
			const auto area = QRectF(QPointF(), QSizeF(size));
			auto back = QLinearGradient(area.topLeft(), area.bottomRight());
			back.setColorAt(0., Ui::Sand::Blend(bg, fg, 0.13));
			back.setColorAt(1., Ui::Sand::Blend(bg, fg, 0.03));
			q.setPen(Qt::NoPen);
			q.setBrush(back);
			q.drawRoundedRect(area, radius, radius);
			const auto cut = area.width() * 0.28;
			PaintSign(
				q,
				area.marginsRemoved({ cut, cut, cut, cut }),
				Sign::Note,
				Ui::Sand::Blend(bg, fg, 0.8));
		}
		return result;
	}

	DocumentData *_document = nullptr;
	DocumentData *_later = nullptr;
	FullMsgId _context;
	std::shared_ptr<Data::DocumentMedia> _media;
	QImage _image;
	mutable QImage _scaled;
	mutable int _radius = 0;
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
		// "The author - The name.mp3" is the usual name of a file.
		auto name = document->filename().trimmed();
		const auto dot = name.lastIndexOf('.');
		if (dot > 0 && name.size() - dot <= 5) {
			name = name.left(dot).trimmed();
		}
		const auto dash = name.indexOf(u" - "_q);
		if (result.performer.isEmpty() && dash > 0) {
			result.performer = name.left(dash).trimmed();
			name = name.mid(dash + 3).trimmed();
		}
		result.title = name.isEmpty()
			? Word("Unknown track", "Без названия")
			: name;
	}
	if (result.performer.isEmpty()) {
		result.performer = Word("Unknown artist", "Неизвестный автор");
	}
	return result;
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

// Some files do not tell their length, it is known only while they play.
[[nodiscard]] QString DurationText(not_null<DocumentData*> document) {
	static auto Known = base::flat_map<DocumentId, crl::time>();
	auto result = document->duration();
	if (result < 1000) {
		if (Current().audio() == document.get()) {
			const auto full = CurrentPosition().full;
			if (full >= 1000) {
				Known[document->id] = full;
			}
		}
		const auto i = Known.find(document->id);
		result = (i != end(Known)) ? i->second : 0;
	}
	return (result < 1000)
		? QString()
		: Ui::FormatDurationText(result / 1000);
}

void DrawLine(
		QPainter &p,
		QRectF area,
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

struct Track {
	HistoryItem *item = nullptr;
	DocumentData *document = nullptr;
	FullMsgId id;
	std::shared_ptr<Cover> cover;
	Names names;

	// The words are cut to the width once, not in each frame.
	mutable int cut = -1;
	mutable QString title;
	mutable QString performer;
};

// The covers of the same tracks are kept when the list changes.
[[nodiscard]] std::map<DocumentData*, std::shared_ptr<Cover>> CoversOf(
		const std::vector<Track> &tracks) {
	auto result = std::map<DocumentData*, std::shared_ptr<Cover>>();
	for (const auto &track : tracks) {
		result.emplace(track.document, track.cover);
	}
	return result;
}

[[nodiscard]] std::vector<not_null<HistoryItem*>> &DemoItems() {
	static auto Result = std::vector<not_null<HistoryItem*>>();
	return Result;
}

// A long list for the measurements, only in the example chats.
void AddExamples(std::vector<Track> &tracks) {
	static const auto Count = qEnvironmentVariableIsEmpty("SANDGRAM_DEMO")
		? 0
		: qEnvironmentVariableIntValue("SANDGRAM_TRACKS");
	const auto from = tracks.size();
	for (auto i = 0; from && int(tracks.size()) < Count; ++i) {
		auto copy = tracks[i % from];
		copy.cover = std::make_shared<Cover>();
		copy.cover->later(copy.document, copy.id);
		tracks.push_back(std::move(copy));
	}
}

// Three small lines move while the music plays.
void PaintBars(QPainter &p, QRectF area, const QColor &color, double play) {
	p.save();
	p.setPen(Qt::NoPen);
	p.setBrush(color);
	const auto time = crl::now() / 1000.;
	const auto step = area.width() / 3.;
	const auto wide = step * 0.56;
	for (auto i = 0; i != 3; ++i) {
		const auto wave = std::abs(std::sin(time * (3.1 + i * 0.9) + i * 1.7));
		const auto part = 0.22 + 0.78 * wave * play;
		const auto high = area.height() * part;
		p.drawRoundedRect(
			QRectF(
				area.x() + i * step + (step - wide) / 2.,
				area.y() + area.height() - high,
				wide,
				high),
			wide / 2.,
			wide / 2.);
	}
	p.restore();
}

[[nodiscard]] QRect TrackPhoto(QRect row) {
	return QRect(
		row.x() + Px(6),
		row.y() + (row.height() - Px(44)) / 2,
		Px(44),
		Px(44));
}

void PaintTrack(
		QPainter &p,
		QRect row,
		const Track &track,
		double active,
		double over,
		double play) {
	const auto fg = Ui::Sand::Fg();
	auto dim = fg;
	dim.setAlphaF(0.62);
	const auto light = std::max(active * 0.13, over * 0.07);
	if (light > 0.) {
		auto back = fg;
		back.setAlphaF(light);
		Ui::Sand::PaintPanel(p, row, back, Px(18));
	}
	const auto photo = TrackPhoto(row);
	track.cover->wake();
	track.cover->paintSquare(p, photo, Px(12));
	const auto cover = std::max(active, over);
	if (cover > 0.) {
		const auto was = p.opacity();
		p.setOpacity(was * cover);
		Ui::Sand::PaintPanel(
			p,
			photo,
			track.cover->has() ? QColor(0, 0, 0, 110) : Ui::Sand::Hover(),
			Px(12));
		const auto color = track.cover->has() ? QColor(255, 255, 255) : fg;
		const auto cut = photo.width() * 0.28;
		const auto inner = QRectF(photo).marginsRemoved({ cut, cut, cut, cut });
		if (active > over) {
			PaintBars(p, inner, color, play);
		} else {
			PaintMorph(p, inner, Sign::Play, Sign::Pause, active * play, color);
		}
		p.setOpacity(was);
	}
	const auto left = photo.x() + photo.width() + Px(10);
	p.setFont(Font(12));
	const auto time = DurationText(track.document);
	const auto timeWidth = p.fontMetrics().horizontalAdvance(time);
	const auto right = row.x() + row.width() - Px(12);
	p.setPen(dim);
	p.drawText(
		QRect(right - timeWidth, row.y(), timeWidth + 1, row.height()),
		Qt::AlignLeft | Qt::AlignVCenter,
		time);
	const auto wide = right - timeWidth - Px(10) - left;
	const auto fresh = (track.cut != wide);
	if (fresh) {
		track.cut = wide;
		track.performer = p.fontMetrics().elidedText(
			track.names.performer,
			Qt::ElideRight,
			wide);
	}
	p.drawText(
		QRect(left, row.y() + Px(29), wide, Px(17)),
		Qt::AlignLeft | Qt::AlignVCenter,
		track.performer);
	p.setPen(fg);
	p.setFont(Font(13, true));
	if (fresh) {
		track.title = p.fontMetrics().elidedText(
			track.names.title,
			Qt::ElideRight,
			wide);
	}
	p.drawText(
		QRect(left, row.y() + Px(10), wide, Px(19)),
		Qt::AlignLeft | Qt::AlignVCenter,
		track.title);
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
	Cover _coverWas;
	Names _namesWas;
	Ui::Sand::Soft _soft;
	Ui::Animations::Simple _change;
	bool _playing = false;
	QPoint _pressed;
	bool _down = false;

};

Bar::Bar(
	not_null<QWidget*> parent,
	not_null<Window::SessionController*> controller,
	Fn<void()> changed)
: RpWidget(parent)
, _controller(controller)
, _changed(std::move(changed))
, _soft([=](int) { update(playButton()); }) {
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
	const auto playing = Playing();
	auto changed = (std::exchange(_playing, playing) != playing);
	if (visible && _shown != now) {
		if (const auto was = _shown.audio(); was && !isHidden()) {
			_coverWas = _cover;
			_namesWas = NamesFor(was);
			_change.stop();
			_change.start([=] {
				update();
				if (!_change.animating()) {
					_coverWas = Cover();
				}
			}, 0., 1., 280, anim::easeOutCubic);
		}
		changed = true;
		_shown = now;
		_cover.set(document, now.contextId());
	}
	if (visible == isHidden()) {
		setVisible(visible);
		Shortcuts::ToggleMediaShortcuts(visible);
		_changed();
		changed = true;
	}
	if (changed) {
		update();
	} else if (visible) {
		// While the music plays only the line is changing.
		const auto area = capsule();
		update(area.x(), area.y() + area.height() - Px(9), area.width(), Px(4));
	}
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
	const auto change = _change.value(1.);
	if (change < 1.) {
		_coverWas.paintRound(p, photo);
		p.setOpacity(change);
	}
	_cover.paintRound(p, photo);
	const auto left = photo.x() + photo.width() + Px(10);
	const auto wide = playButton().x() - Px(8) - left;
	const auto paintNames = [&](const Names &names, double part, int shift) {
		p.setOpacity(part);
		p.setPen(fg);
		p.setFont(Font(13, true));
		p.drawText(
			QRect(left, area.y() + Px(9) + shift, wide, Px(19)),
			Qt::AlignLeft | Qt::AlignVCenter,
			p.fontMetrics().elidedText(names.title, Qt::ElideRight, wide));
		p.setPen(Ui::Sand::Sub());
		p.setFont(Font(12));
		p.drawText(
			QRect(left, area.y() + Px(28) + shift, wide, Px(17)),
			Qt::AlignLeft | Qt::AlignVCenter,
			p.fontMetrics().elidedText(names.performer, Qt::ElideRight, wide));
		p.setOpacity(1.);
	};
	if (change < 1.) {
		paintNames(
			_namesWas,
			std::max(1. - 2. * change, 0.),
			-int(Px(8) * change));
	}
	paintNames(NamesFor(document), change, int(Px(8) * (1. - change)));
	const auto play = playButton(), next = nextButton();
	Ui::Sand::PaintCircle(p, play, Ui::Sand::Accent());
	const auto inner = [](QRect button) {
		const auto skip = button.width() * 0.22;
		return QRectF(button).marginsRemoved({ skip, skip, skip, skip });
	};
	PaintMorph(
		p,
		inner(play),
		Sign::Play,
		Sign::Pause,
		_soft.to(0, _playing ? 1. : 0.),
		Ui::Sand::OnAccent());
	_soft.start();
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

// Keys of smooth changes, the zones of the player are below.
constexpr auto kPress = 100;
constexpr auto kPlay = 200;
constexpr auto kCover = 201;
constexpr auto kShuffle = 202;
constexpr auto kRepeat = 203;
constexpr auto kSaved = 204;
constexpr auto kTab = 205;
constexpr auto kOverRow = 1000;
constexpr auto kActiveRow = 1000000;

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
	[[nodiscard]] bool wide() const;
	[[nodiscard]] double openRatio() const;
	[[nodiscard]] QRect photo() const;
	[[nodiscard]] QRect rowRect(int index) const;
	void repaint(int key);
	void setSign(QPainter &p, Zone what, Sign shape, double skip, QColor color);
	void beginChange(const Cover &was);
	void toggleOpen();
	void switchList(bool mine);
	void scrollTo(int value, bool smooth);
	void tick();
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
	base::Timer _timer;
	Ui::Sand::Soft _soft;
	Ui::Animations::Simple _appear;
	Ui::Animations::Simple _opening;
	Ui::Animations::Simple _change;
	Ui::Animations::Simple _turn;
	Ui::Animations::Simple _scrolling;
	int _scrollTo = 0;
	Cover _coverWas;
	Names _namesWas;
	QColor _tintWas;
	bool _playing = false;
	bool _hiding = false;
	SandOver::Below _below{ this };
	QImage _base; // The card without the rows, for the scrolling.
	bool _apart = false;

};

Panel::Panel(
	QWidget *parent,
	not_null<Window::SessionController*> controller,
	bool mine)
: RpWidget(parent)
, _controller(controller)
, _mine(mine || !Current().audio())
, _soft([=](int key) { repaint(key); })
, _playing(Playing()) {
	setFocusPolicy(Qt::StrongFocus);
	setMouseTracking(true);
	setAccessibleName(Word("Player", "Плеер"));
	SandOver::Cover(this);
	hide();
	setGeometry(parent->rect());
	_below.take();
	static_cast<Ui::RpWidget*>(parent)->sizeValue(
	) | rpl::on_next([=](QSize size) {
		if (this->size() != size) {
			_below.forget();
			_base = QImage();
		}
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
		const auto was = _cover;
		if (_cover.refresh()) {
			beginChange(was);
			_tint = _cover.tint();
		}
		auto changed = false;
		for (const auto &track : _tracks) {
			changed = track.cover->refresh() || changed;
		}
		if (changed) {
			update(side());
		}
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
	_timer.setCallback([=] { tick(); });
	_timer.callEach(Ui::Sand::Weak() ? 250 : 100);
	show();
	raise();
	setFocus();
	_appear.start([=] {
		update();
		if (!_appear.animating() && !_hiding) {
			_below.ready();
		}
	}, 0., 1., 240, anim::easeOutCirc);
}

void Panel::tick() {
	const auto playing = Playing();
	if (_playing != playing) {
		_playing = playing;
		update(card());
		return;
	} else if (!playing) {
		return;
	}
	// Only the line and the small lines on the cover are changing.
	update(zone(Zone::Seek).marginsAdded({ Px(4), 0, Px(4), Px(20) }));
	if (!wide()) {
		return;
	}
	for (auto i = 0; i != int(_tracks.size()); ++i) {
		if (_tracks[i].document == _shown.audio()) {
			update(TrackPhoto(rowRect(i)).intersected(list()));
		}
	}
}

void Panel::repaint(int key) {
	if (key >= kOverRow) {
		update(list());
	} else if (key == kCover) {
		const auto add = Px(40);
		update(photo().marginsAdded({ add, add, add, add }));
	} else if (key == kPlay) {
		update(zone(Zone::Play));
		update(list());
	} else if (key == kShuffle) {
		update(zone(Zone::Shuffle));
	} else if (key == kRepeat) {
		update(zone(Zone::Repeat));
	} else if (key == kSaved) {
		update(zone(Zone::Add));
	} else if (key == kTab) {
		update(side());
	} else {
		update(zone(Zone(key % kPress)).marginsAdded(
			{ Px(4), Px(4), Px(4), Px(4) }));
	}
}

void Panel::beginChange(const Cover &was) {
	_coverWas = was;
	_tintWas = _tint;
	_change.stop();
	_change.start([=] {
		update(card());
		if (!_change.animating()) {
			_namesWas = Names();
			_coverWas = Cover();
		}
	}, 0., 1., 340, anim::easeOutCubic);
}

void Panel::toggleOpen() {
	_open = !_open;
	_opening.start([=] {
		update();
	}, _open ? 0. : 1., _open ? 1. : 0., 260, anim::easeOutQuint);
}

void Panel::switchList(bool mine) {
	if (_mine == mine) {
		return;
	}
	_mine = mine;
	_scrolling.stop();
	_scroll = _scrollTo = 0;
	_overRow = -1;
	refreshTracks();
	_turn.start([=] {
		update(side());
	}, 0., 1., 220, anim::easeOutCubic);
}

void Panel::scrollTo(int value, bool smooth) {
	const auto full = int(_tracks.size()) * Px(56);
	_scrollTo = std::clamp(value, 0, std::max(full - list().height(), 0));
	const auto apply = [=] {
		_scroll = int(base::SafeRound(_scrolling.value(_scrollTo)));
		update(list());
	};
	if (smooth && _scroll != _scrollTo) {
		_scrolling.start(apply, _scroll, _scrollTo, 200, anim::easeOutCubic);
	} else {
		_scrolling.stop();
		apply();
	}
}

double Panel::openRatio() const {
	return (width() >= Px(730)) ? _opening.value(_open ? 1. : 0.) : 0.;
}

QRect Panel::photo() const {
	const auto area = card();
	const auto side = std::min(Px(212), area.height() - Px(258));
	return QRect(
		area.x() + (Px(344) - side) / 2,
		area.y() + Px(62),
		side,
		side);
}

QRect Panel::rowRect(int index) const {
	const auto area = list();
	return QRect(
		area.x(),
		area.y() + index * Px(56) - _scroll,
		area.width(),
		Px(56));
}

bool Panel::wide() const {
	return _open && (width() >= Px(730)) && !_opening.animating();
}

QRect Panel::card() const {
	const auto w = anim::interpolate(Px(344), Px(700), openRatio());
	const auto h = std::min(Px(470), height() - Px(16));
	return QRect((width() - w) / 2, (height() - h) / 2, w, h);
}

QRect Panel::side() const {
	const auto area = card();
	const auto skip = Px(10);
	return QRect(
		area.x() + Px(352),
		area.y() + skip,
		Px(700 - 352) - skip,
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
	if (const auto was = _shown.audio(); was && own && was != document) {
		_namesWas = NamesFor(was);
		beginChange(_cover);
	}
	_shown = own ? now : AudioMsgId();
	_cover.set(own ? document : nullptr, now.contextId());
	_tint = _cover.tint();
	update();
}

void Panel::refreshTracks() {
	auto was = CoversOf(base::take(_tracks));
	const auto push = [&](HistoryItem *item) {
		const auto media = item ? item->media() : nullptr;
		const auto document = media ? media->document() : nullptr;
		if (!document || !document->isSong()) {
			return;
		}
		auto &cover = was[document];
		if (!cover) {
			cover = std::make_shared<Cover>();
			cover->later(document, item->fullId());
		}
		_tracks.push_back({
			.item = item,
			.document = document,
			.id = item->fullId(),
			.cover = cover,
			.names = NamesFor(document),
		});
	};
	_base = QImage();
	if (_mine) {
		const auto self = _controller->session().userPeerId();
		auto &music = _controller->session().data().savedMusic();
		for (const auto &item : music.list(self)) {
			push(item);
		}
		for (const auto &item : DemoItems()) {
			push(item);
		}
	} else if (_shown.audio()) {
		for (const auto &item : Player()->sandQueue()) {
			push(item);
		}
	}
	AddExamples(_tracks);
	clampScroll();
	update();
}

void Panel::clampScroll() {
	const auto full = int(_tracks.size()) * Px(56);
	_scroll = std::clamp(_scroll, 0, std::max(full - list().height(), 0));
	_scrollTo = _scrolling.animating()
		? std::clamp(_scrollTo, 0, std::max(full - list().height(), 0))
		: _scroll;
}

void Panel::paintEvent(QPaintEvent *e) {
	const auto shown = _appear.value(_hiding ? 0. : 1.);
	if (_hiding && !_appear.animating()) {
		return;
	}
	auto p = QPainter(this);
	p.setRenderHint(QPainter::Antialiasing);
	const auto rows = list();
	const auto quiet = (shown == 1.)
		&& wide()
		&& !_change.animating()
		&& !_hiding;
	if (quiet && rows.contains(e->rect())) {
		// Only the list has moved, all the rest is ready.
		if (_base.isNull()) {
			const auto ratio = style::DevicePixelRatio();
			_base = QImage(rows.size() * ratio, QImage::Format_RGB32);
			_base.setDevicePixelRatio(ratio);
			_base.fill(Qt::black);
			auto q = QPainter(&_base);
			q.setRenderHint(QPainter::Antialiasing);
			q.translate(-rows.topLeft());
			q.setClipRect(rows);
			_apart = true;
			paintCard(q);
			paintSide(q);
			_apart = false;
		}
		p.drawImage(rows.topLeft(), _base);
		paintList(p);
		_soft.start();
		return;
	} else if (e->rect().intersects(rows)) {
		_base = QImage();
	}
	_below.paint(p, e->rect());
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
	const auto open = openRatio();
	if (open > 0. && side().intersects(e->rect())) {
		p.setClipRect(area, Qt::IntersectClip);
		p.setOpacity(p.opacity() * std::max(open * 1.6 - 0.6, 0.));
		paintSide(p);
	}
	_soft.start();
}

void Panel::setSign(
		QPainter &p,
		Zone what,
		Sign shape,
		double skip,
		QColor color) {
	const auto button = QRectF(zone(what));
	const auto over = _soft.to(int(what), (_over == what) ? 1. : 0.);
	const auto press = _soft.to(
		kPress + int(what),
		(_pressed == what) ? 1. : 0.,
		110);
	const auto cut = button.width() * (skip + 0.012 - 0.024 * over + 0.05 * press);
	PaintSign(
		p,
		button.marginsRemoved({ cut, cut, cut, cut }),
		shape,
		color,
		0.86 + 0.14 * over);
}

void Panel::paintCard(QPainter &p) {
	const auto area = card();
	const auto fg = Ui::Sand::Fg();
	auto dim = fg;
	dim.setAlphaF(0.62);

	auto path = QPainterPath();
	path.addRoundedRect(area, Px(34), Px(34));
	p.save();
	const auto change = _change.value(1.);
	const auto fill = [&](const QColor &tint) {
		if (tint.isValid()) {
			auto gradient = Ui::Sand::TintGradient(tint, area.height());
			gradient.setStart(0, area.y());
			gradient.setFinalStop(0, area.y() + area.height());
			p.fillPath(path, gradient);
		} else {
			p.fillPath(path, Ui::Sand::Blend(
				Ui::Sand::Bg(),
				Ui::Sand::Panel(),
				0.6));
		}
	};
	const auto opacity = p.opacity();
	if (change < 1.) {
		fill(_tintWas);
		p.setOpacity(opacity * change);
	}
	fill(_tint);
	p.setOpacity(opacity);
	p.setClipPath(path, Qt::IntersectClip);
	// The cover is a little smaller while the music is paused.
	const auto grown = _soft.to(
		kCover,
		(Playing() || !_shown.audio()) ? 1. : 0.,
		420,
		anim::easeOutBack);
	const auto paintPhoto = [&](const Cover &cover, const QColor &tint, double scale) {
		const auto full = photo();
		const auto center = QRectF(full).center();
		p.save();
		p.translate(center);
		p.scale(scale, scale);
		p.translate(-center);
		const auto side = full.width();
		// Soft light of the cover, lighter than the card.
		auto light = QRadialGradient(center, side * 0.86);
		auto shine = tint.isValid() ? Ui::Sand::Blend(tint, fg, 0.22) : fg;
		shine.setAlphaF(tint.isValid() ? 0.62 : 0.10);
		light.setColorAt(0.5, shine);
		auto none = shine;
		none.setAlphaF(shine.alphaF() * 0.25);
		light.setColorAt(0.8, none);
		none.setAlphaF(0.);
		light.setColorAt(1., none);
		p.fillRect(full.marginsAdded({ side, side, side, side }), light);
		cover.paintSquare(p, full, Px(30));
		p.restore();
	};
	const auto size = 0.88 + 0.12 * grown;
	if (change < 1.) {
		p.setOpacity(opacity * (1. - change));
		paintPhoto(_coverWas, _tintWas, size * (1. - 0.08 * change));
		p.setOpacity(opacity * change);
	}
	paintPhoto(_cover, _tint, size * (0.92 + 0.08 * change));
	p.setOpacity(opacity);
	p.restore();

	auto pen = QPen(_tint.isValid()
		? Ui::Sand::Blend(Ui::Sand::Bg(), _tint, 0.4)
		: Ui::Sand::Hover());
	p.setPen(pen);
	p.setBrush(Qt::NoBrush);
	p.drawPath(path);

	const auto sign = [&](Zone what, Sign shape, double skip, QColor color) {
		setSign(p, what, shape, skip, color);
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
	const auto paintNames = [&](const Names &names, double part, int shift) {
		p.setOpacity(opacity * part);
		p.setPen(fg);
		p.setFont(Font(20, true));
		p.drawText(
			QRect(title.x() + shift, title.y(), title.width(), Px(29)),
			Qt::AlignLeft | Qt::AlignVCenter,
			p.fontMetrics().elidedText(
				names.title,
				Qt::ElideRight,
				title.width()));
		p.setPen(dim);
		p.setFont(Font(13));
		p.drawText(
			QRect(title.x() + shift, title.y() + Px(29), title.width(), Px(20)),
			Qt::AlignLeft | Qt::AlignVCenter,
			p.fontMetrics().elidedText(
				names.performer,
				Qt::ElideRight,
				title.width()));
		p.setOpacity(opacity);
	};
	const auto renamed = (change < 1.) && !_namesWas.title.isEmpty();
	if (renamed) {
		paintNames(
			_namesWas,
			std::max(1. - change * 2., 0.),
			-int(Px(10) * change));
	}
	paintNames(
		names,
		renamed ? change : 1.,
		renamed ? int(Px(14) * (1. - change)) : 0);

	if (document) {
		const auto saved = _controller->session().data().savedMusic().has(
			document);
		const auto part = _soft.to(kSaved, saved ? 1. : 0., 220);
		const auto button = zone(Zone::Add);
		Ui::Sand::PaintCircle(p, button, Ui::Sand::Blend(
			buttonBg(),
			Ui::Sand::Accent(),
			part));
		const auto cut = button.width()
			* (0.26 + 0.05 * _soft.to(
				kPress + int(Zone::Add),
				(_pressed == Zone::Add) ? 1. : 0.,
				110));
		PaintMorph(
			p,
			QRectF(button).marginsRemoved({ cut, cut, cut, cut }),
			Sign::Plus,
			Sign::Check,
			part,
			Ui::Sand::Blend(fg, Ui::Sand::OnAccent(), part));
	}

	const auto position = CurrentPosition();
	const auto progress = (_seeking >= 0.) ? _seeking : position.progress;
	const auto seek = zone(Zone::Seek);
	const auto thick = _soft.to(
		int(Zone::Seek),
		(_over == Zone::Seek || _pressed == Zone::Seek) ? 1. : 0.);
	const auto high = Px(4) + Px(3) * thick;
	DrawLine(
		p,
		QRectF(
			seek.x(),
			seek.y() + Px(9) - high / 2.,
			seek.width(),
			high),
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
	const auto dot = [&](Zone what, bool on) {
		const auto button = zone(what);
		const auto size = Px(4);
		const auto shown = _soft.to(
			(what == Zone::Shuffle) ? kShuffle : kRepeat,
			on ? 1. : 0.,
			200);
		if (shown > 0.) {
			p.setOpacity(opacity * shown);
			Ui::Sand::PaintCircle(p, QRect(
				button.x() + (button.width() - size) / 2,
				button.y() + button.height() - size,
				size,
				size), fg);
			p.setOpacity(opacity);
		}
	};
	dot(Zone::Shuffle, shuffle);
	dot(Zone::Repeat, repeat == Media::RepeatMode::All);
	if (repeat == Media::RepeatMode::One) {
		p.setPen(fg);
		p.setFont(Font(9, true));
		p.drawText(zone(Zone::Repeat), Qt::AlignCenter, u"1"_q);
	}
	sign(Zone::Previous, Sign::Previous, 0.22, fg);
	sign(Zone::Next, Sign::Next, 0.22, fg);
	const auto button = QRectF(zone(Zone::Play));
	const auto press = _soft.to(
		kPress + int(Zone::Play),
		(_pressed == Zone::Play) ? 1. : 0.,
		110);
	p.save();
	p.translate(button.center());
	p.scale(1. - 0.08 * press, 1. - 0.08 * press);
	p.translate(-button.center());
	Ui::Sand::PaintCircle(p, zone(Zone::Play), Ui::Sand::Accent());
	const auto cut = button.width() * 0.26;
	PaintMorph(
		p,
		button.marginsRemoved({ cut, cut, cut, cut }),
		Sign::Play,
		Sign::Pause,
		_soft.to(kPlay, Playing() ? 1. : 0.),
		Ui::Sand::OnAccent());
	p.restore();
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
	const auto tab = [&](Zone what, const QString &text, double active) {
		p.setPen(Ui::Sand::Blend(fg, Ui::Sand::OnAccent(), active));
		p.setFont(Font(12, true));
		const auto button = zone(what);
		p.drawText(button, Qt::AlignCenter, p.fontMetrics().elidedText(
			text,
			Qt::ElideRight,
			button.width() - Px(8)));
	};
	for (const auto what : { Zone::TabQueue, Zone::TabMine, Zone::TabChat }) {
		Ui::Sand::PaintPanel(
			p,
			zone(what),
			_tint.isValid() ? buttonBg() : Ui::Sand::Hover());
	}
	// The white capsule slides between the tabs.
	const auto mine = _soft.to(kTab, _mine ? 1. : 0., 220);
	const auto from = zone(Zone::TabQueue), to = zone(Zone::TabMine);
	Ui::Sand::PaintPanel(
		p,
		from.translated(int(base::SafeRound((to.x() - from.x()) * mine)), 0),
		Ui::Sand::Accent());
	tab(Zone::TabQueue, Word("Queue", "Очередь"), 1. - mine);
	tab(Zone::TabMine, Word("My music", "Моя музыка"), mine);
	tab(Zone::TabChat, Word("From the chat", "Из чата"), 0.);
	if (!_apart) {
		paintList(p);
	}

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
	const auto turn = _turn.value(1.);
	const auto shift = int(base::SafeRound((1. - turn) * Px(12)));
	p.setOpacity(p.opacity() * turn);
	const auto step = Px(56);
	const auto from = _scroll / step;
	const auto till = std::min(
		(_scroll + area.height()) / step + 1,
		int(_tracks.size()));
	for (auto i = from; i < till; ++i) {
		const auto &track = _tracks[i];
		const auto row = rowRect(i).translated(0, shift);
		PaintTrack(
			p,
			row,
			track,
			_soft.to(
				kActiveRow + int(track.document->id % 100000),
				(track.document == _shown.audio()) ? 1. : 0.),
			_soft.to(kOverRow + i, (i == _overRow) ? 1. : 0.),
			_soft.to(kPlay, Playing() ? 1. : 0.));
	}
	p.restore();
}

void Panel::press(Zone what, QPoint point) {
	auto &settings = Core::App().settings();
	const auto document = _shown.audio();
	switch (what) {
	case Zone::Outside:
	case Zone::Close: hideAnimated(); break;
	case Zone::Side: toggleOpen(); break;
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
		switchList(what == Zone::TabMine);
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
	if (_pressed == Zone::Seek || _pressed == Zone::Volume) {
		drag(_pressed, e->pos());
	} else {
		repaint(int(_pressed));
	}
}

void Panel::mouseMoveEvent(QMouseEvent *e) {
	if (_pressed == Zone::Seek || _pressed == Zone::Volume) {
		drag(_pressed, e->pos());
		return;
	}
	const auto over = find(e->pos());
	const auto row = rowAt(e->pos());
	if (_over != over || _overRow != row) {
		const auto was = std::exchange(_over, over);
		_overRow = row;
		for (const auto one : { was, over }) {
			if (one != Zone::None && one != Zone::Outside && one != Zone::Card) {
				repaint(int(one));
			}
		}
		setCursor((over == Zone::Outside
			|| over == Zone::Card
			|| (over == Zone::Row && row < 0))
			? style::cur_default
			: style::cur_pointer);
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
	} else {
		update(card());
	}
}

void Panel::wheelEvent(QWheelEvent *e) {
	if (wide() && side().contains(e->position().toPoint())) {
		const auto exact = (e->pixelDelta().y() != 0);
		const auto delta = exact
			? e->pixelDelta().y()
			: (e->angleDelta().y() * Px(84) / 120);
		const auto wanted = _scrollTo - delta;
		scrollTo(wanted, !exact);
		const auto rest = int(_tracks.size()) * Px(56)
			- list().height()
			- _scrollTo;
		if (_mine && delta < 0 && rest < Px(280)) {
			_controller->session().data().savedMusic().loadMore(
				_controller->session().userPeerId());
		}
		_overRow = rowAt(e->position().toPoint());
		update(list());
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
	_below.forget();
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


// The music instead of the chats.
class Section final : public Ui::RpWidget {
public:
	Section(
		not_null<Ui::RpWidget*> parent,
		not_null<Window::SessionController*> controller);

	void place(int bottomSkip);
	void showAnimated();
	void hideAnimated();

protected:
	void paintEvent(QPaintEvent *e) override;
	void resizeEvent(QResizeEvent *e) override;
	void mouseMoveEvent(QMouseEvent *e) override;
	void mousePressEvent(QMouseEvent *e) override;
	void mouseReleaseEvent(QMouseEvent *e) override;
	void wheelEvent(QWheelEvent *e) override;
	void leaveEventHook(QEvent *e) override;

private:
	enum class Tab {
		Mine,
		Chats,
		Queue,
	};
	static constexpr auto kNone = -1;
	static constexpr auto kMix = -2;
	static constexpr auto kTabs = -10; // And below, one for every tab.

	[[nodiscard]] bool narrow() const;
	[[nodiscard]] QRect tabRect(int index) const;
	[[nodiscard]] QRect mixRect() const;
	[[nodiscard]] QRect list() const;
	[[nodiscard]] QRect rowRect(int index) const;
	[[nodiscard]] int find(QPoint point) const;
	[[nodiscard]] int maxScroll() const;
	void repaint(int key);
	void scrollTo(int value, bool smooth);
	void switchTab(Tab tab);
	void refresh();
	void search();
	void loadChats(bool more);
	void mix();
	void animate(bool show);
	void tick();

	const not_null<Window::SessionController*> _controller;
	Ui::InputField *_field = nullptr;
	Tab _tab = Tab::Mine;
	std::vector<Track> _tracks;
	std::vector<FullMsgId> _found;
	Data::MessagePosition _offset;
	int32 _rate = 0;
	int _request = 0;
	bool _loading = false;
	bool _all = false;
	QString _query;
	base::Timer _searchTimer;
	base::Timer _timer;
	bool _playing = false;
	int _over = kNone;
	int _down = kNone;
	int _scroll = 0;
	int _scrollTo = 0;
	int _bottomSkip = 0;
	Ui::Sand::Soft _soft;
	Ui::Animations::Simple _scrolling;
	Ui::Animations::Simple _slide;
	Ui::Animations::Simple _turn;
	Ui::Animations::Simple _shown;
	QPixmap _cache;
	bool _hiding = false;

};

Section::Section(
	not_null<Ui::RpWidget*> parent,
	not_null<Window::SessionController*> controller)
: RpWidget(parent)
, _controller(controller)
, _field(Ui::CreateChild<Ui::InputField>(
	this,
	st::dialogsFilter,
	rpl::single(Word("Search", "Поиск"))))
, _searchTimer([=] { search(); })
, _timer([=] { tick(); })
, _playing(Playing())
, _soft([=](int key) { repaint(key); }) {
	setMouseTracking(true);
	setAccessibleName(Word("Music", "Музыка"));
	setAttribute(Qt::WA_OpaquePaintEvent);

	_field->changes() | rpl::on_next([=] {
		_searchTimer.callOnce((_tab == Tab::Chats) ? 350 : 60);
	}, lifetime());
	_field->cancelled() | rpl::on_next([=] {
		if (_field->getLastText().isEmpty()) {
			SetSection(_controller, false);
		} else {
			_field->setText(QString());
		}
	}, lifetime());

	rpl::merge(
		Player()->trackChanged() | rpl::to_empty,
		Player()->stops(kSong),
		Player()->playlistChanges(kSong)
	) | rpl::on_next([=] {
		if (_tab == Tab::Queue) {
			refresh();
		}
		update();
	}, lifetime());

	const auto session = &controller->session();
	auto &music = session->data().savedMusic();
	music.changed() | rpl::on_next([=] {
		if (_tab == Tab::Mine) {
			refresh();
		}
	}, lifetime());
	session->downloaderTaskFinished() | rpl::on_next([=] {
		auto changed = false;
		for (const auto &track : _tracks) {
			changed = track.cover->refresh() || changed;
		}
		if (changed) {
			update(list());
		}
	}, lifetime());
	session->data().itemRemoved(
	) | rpl::on_next([=](not_null<const HistoryItem*> item) {
		if (ranges::contains(_tracks, item.get(), &Track::item)) {
			_tracks.clear();
			crl::on_main(this, [=] { refresh(); });
		}
	}, lifetime());
	music.loadIds();
	music.loadMore(session->userPeerId());
	refresh();
	_timer.callEach(Ui::Sand::Weak() ? 250 : 100);
}

void Section::place(int bottomSkip) {
	_bottomSkip = bottomSkip;
	const auto parent = parentWidget();
	setGeometry(
		0,
		0,
		parent->width(),
		std::max(parent->height() - bottomSkip, 0));
}

void Section::resizeEvent(QResizeEvent *e) {
	const auto left = st::sandTitleLeft;
	_field->resizeToWidth(std::max(width() - 2 * left, Px(60)));
	_field->move(left, st::sandTitleHeight + Px(6));
	_field->setVisible(!narrow() && !_shown.animating());
	_scroll = _scrollTo = std::clamp(_scrollTo, 0, maxScroll());
	_scrolling.stop();
}

bool Section::narrow() const {
	return width() < Px(180);
}

QRect Section::tabRect(int index) const {
	const auto left = Px(10);
	const auto skip = Px(5);
	const auto right = left + Ui::Sand::Gap();
	const auto wide = (width() - left - right - 2 * skip) / 3;
	return QRect(
		left + index * (wide + skip),
		_field->y() + _field->height() + Px(10),
		wide,
		Px(34));
}

QRect Section::mixRect() const {
	const auto tab = tabRect(0);
	return QRect(
		tab.x(),
		tab.y() + tab.height() + Px(6),
		width() - tab.x() * 2 - Ui::Sand::Gap(),
		Px(42));
}

QRect Section::list() const {
	const auto top = narrow()
		? st::sandTitleHeight
		: (mixRect().y() + mixRect().height() + Px(4));
	const auto left = narrow() ? 0 : Px(10);
	return QRect(
		left,
		top,
		width() - left * 2 - (narrow() ? 0 : Ui::Sand::Gap()),
		std::max(height() - top - (_bottomSkip ? 0 : Px(16)), 0));
}

QRect Section::rowRect(int index) const {
	const auto area = list();
	return QRect(
		area.x(),
		area.y() + index * Px(56) - _scroll,
		area.width(),
		Px(56));
}

int Section::maxScroll() const {
	return std::max(int(_tracks.size()) * Px(56) - list().height(), 0);
}

int Section::find(QPoint point) const {
	if (list().contains(point)) {
		const auto index = (point.y() - list().y() + _scroll) / Px(56);
		return (index < int(_tracks.size())) ? index : kNone;
	} else if (narrow()) {
		return kNone;
	}
	for (auto i = 0; i != 3; ++i) {
		if (tabRect(i).contains(point)) {
			return kTabs - i;
		}
	}
	return (!_tracks.empty() && mixRect().contains(point)) ? kMix : kNone;
}

void Section::repaint(int key) {
	if (key == kTab) {
		update(0, tabRect(0).y(), width(), tabRect(0).height());
	} else if (key == kShuffle) {
		update(mixRect());
	} else {
		update(list());
	}
}

void Section::tick() {
	const auto playing = Playing();
	if (std::exchange(_playing, playing) != playing) {
		update(list());
	} else if (playing && !_shown.animating()) {
		for (auto i = 0; i != int(_tracks.size()); ++i) {
			if (_tracks[i].document == Current().audio()) {
				update(TrackPhoto(rowRect(i)).intersected(list()));
			}
		}
	}
}

void Section::scrollTo(int value, bool smooth) {
	_scrollTo = std::clamp(value, 0, maxScroll());
	const auto apply = [=] {
		_scroll = int(base::SafeRound(_scrolling.value(_scrollTo)));
		update(list());
	};
	if (smooth && _scroll != _scrollTo) {
		_scrolling.start(apply, _scroll, _scrollTo, 200, anim::easeOutCubic);
	} else {
		_scrolling.stop();
		apply();
	}
	if (_scrollTo + Px(280) >= maxScroll()) {
		if (_tab == Tab::Mine) {
			_controller->session().data().savedMusic().loadMore(
				_controller->session().userPeerId());
		} else if (_tab == Tab::Chats) {
			loadChats(true);
		}
	}
}

void Section::switchTab(Tab tab) {
	if (_tab == tab) {
		return;
	}
	const auto from = _slide.value(double(int(_tab)));
	_tab = tab;
	_slide.start([=] {
		repaint(kTab);
	}, from, double(int(tab)), 240, anim::easeOutCubic);
	_over = _down = kNone;
	_scrolling.stop();
	_scroll = _scrollTo = 0;
	if (tab == Tab::Chats && _found.empty()) {
		loadChats(false);
	}
	refresh();
	_turn.start([=] {
		update(list().united(mixRect()));
	}, 0., 1., 220, anim::easeOutCubic);
}

void Section::search() {
	const auto query = _field->getLastText().trimmed();
	if (_query == query) {
		return;
	}
	_query = query;
	_scrolling.stop();
	_scroll = _scrollTo = 0;
	_found.clear();
	_offset = Data::MessagePosition();
	_rate = 0;
	_all = false;
	if (_tab == Tab::Chats) {
		loadChats(false);
	}
	refresh();
}

void Section::loadChats(bool more) {
	if (more && (_loading || _all)) {
		return;
	}
	_loading = true;
	const auto request = ++_request;
	const auto first = _found.empty();
	_controller->session().api().requestGlobalMedia(
		Storage::SharedMediaType::MusicFile,
		_query,
		_rate,
		_offset,
		false,
		crl::guard(this, [=](Api::GlobalMediaResult result) {
			if (request != _request) {
				return;
			}
			_loading = false;
			_all = result.messageIds.empty();
			_rate = result.offsetRate;
			_offset = result.offsetPosition;
			for (const auto &position : result.messageIds) {
				if (!ranges::contains(_found, position.fullId)) {
					_found.push_back(position.fullId);
				}
			}
			if (_tab == Tab::Chats) {
				refresh();
				if (first && !_tracks.empty()) {
					_turn.start([=] {
						update(list().united(mixRect()));
					}, 0., 1., 220, anim::easeOutCubic);
				}
			}
		}));
}

void Section::refresh() {
	auto was = CoversOf(base::take(_tracks));
	const auto push = [&](HistoryItem *item) {
		const auto media = item ? item->media() : nullptr;
		const auto document = media ? media->document() : nullptr;
		if (!document || !document->isSong()) {
			return;
		}
		if (_tab != Tab::Chats && !_query.isEmpty()) {
			const auto names = NamesFor(document);
			if (!names.title.contains(_query, Qt::CaseInsensitive)
				&& !names.performer.contains(_query, Qt::CaseInsensitive)) {
				return;
			}
		}
		auto &cover = was[document];
		if (!cover) {
			cover = std::make_shared<Cover>();
			cover->later(document, item->fullId());
		}
		_tracks.push_back({
			.item = item,
			.document = document,
			.id = item->fullId(),
			.cover = cover,
			.names = NamesFor(document),
		});
	};
	auto &data = _controller->session().data();
	if (_tab == Tab::Mine) {
		for (const auto &item : data.savedMusic().list(
				_controller->session().userPeerId())) {
			push(item);
		}
		for (const auto &item : DemoItems()) {
			push(item);
		}
	} else if (_tab == Tab::Chats) {
		for (const auto &id : _found) {
			push(data.message(id));
		}
	} else if (const auto now = Current().audio()) {
		if (&now->session() == &_controller->session()) {
			for (const auto &item : Player()->sandQueue()) {
				push(item);
			}
		}
	}
	AddExamples(_tracks);
	_scroll = std::clamp(_scroll, 0, maxScroll());
	_scrollTo = std::clamp(_scrollTo, 0, maxScroll());
	update();
}

void Section::mix() {
	if (_tracks.empty()) {
		return;
	}
	auto &settings = Core::App().settings();
	settings.setPlayerOrderMode(Media::OrderMode::Shuffle);
	Core::App().saveSettingsDelayed();
	const auto &track = _tracks[base::RandomIndex(int(_tracks.size()))];
	Player()->play(AudioMsgId(track.document, track.id));
}

void Section::animate(bool show) {
	// One picture moves instead of all the rows.
	const auto from = _shown.value(show ? 0. : 1.);
	_shown.stop();
	_field->setVisible(!narrow());
	_cache = Ui::GrabWidget(this);
	_field->hide();
	_hiding = !show;
	setAttribute(Qt::WA_OpaquePaintEvent, false);
	_shown.start([=] {
		update();
		if (_shown.animating()) {
			return;
		}
		_cache = QPixmap();
		if (_hiding) {
			hide();
			deleteLater();
		} else {
			_field->setVisible(!narrow());
			setAttribute(Qt::WA_OpaquePaintEvent);
		}
	}, from, show ? 1. : 0., show ? 240 : 170, anim::easeOutCubic);
}

void Section::showAnimated() {
	show();
	raise();
	animate(true);
}

void Section::hideAnimated() {
	if (_hiding) {
		return;
	}
	setAttribute(Qt::WA_TransparentForMouseEvents);
	if (_field->hasFocus()) {
		_controller->widget()->setInnerFocus();
	}
	animate(false);
}

void Section::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);
	const auto shown = _shown.value(_hiding ? 0. : 1.);
	{
		// The list of chats is below, only the panel itself is the same.
		p.setOpacity(_cache.isNull() ? 1. : shown);
		Liquid::Clear(p, rect());
		Liquid::Glass(p, parentWidget()->rect().translated(-pos()).marginsRemoved({
			0,
			Px(6),
			Px(4),
			Px(16) }), Px(27));
		p.setOpacity(1.);
	}
	if (!_cache.isNull()) {
		p.setOpacity(shown);
		p.fillRect(e->rect(), st::dialogsBg);
		p.drawPixmap(int(base::SafeRound((shown - 1.) * Px(22))), 0, _cache);
		return;
	}
	p.fillRect(e->rect(), st::dialogsBg);
	p.setRenderHint(QPainter::Antialiasing);
	const auto fg = Ui::Sand::Fg();
	const auto sub = Ui::Sand::Sub();
	// While the list moves the title and the tabs are not painted.
	const auto head = !list().contains(e->rect());
	if (!narrow() && head) {
		const auto &font = st::sandTitleFont;
		p.setFont(font);
		p.setPen(st::windowBoldFg);
		p.drawText(
			QRect(
				st::sandTitleLeft,
				st::sandTitleTop,
				width() - 2 * st::sandTitleLeft,
				Px(36)),
			Qt::AlignLeft | Qt::AlignVCenter,
			Word("Music", "Музыка"));

		const auto position = _slide.value(double(int(_tab)));
		for (auto i = 0; i != 3; ++i) {
			Ui::Sand::PaintPanel(p, tabRect(i), Ui::Sand::Hover());
		}
		const auto step = tabRect(1).x() - tabRect(0).x();
		Ui::Sand::PaintPanel(
			p,
			tabRect(0).translated(int(base::SafeRound(step * position)), 0),
			Ui::Sand::Accent());
		const auto texts = std::array<QString, 3>{ {
			Word("Mine", "Моя"),
			Word("From chats", "Из чатов"),
			Word("Queue", "Очередь") } };
		p.setFont(Font(12, true));
		for (auto i = 0; i != 3; ++i) {
			const auto active = std::max(1. - std::abs(position - i), 0.);
			p.setPen(Ui::Sand::Blend(fg, Ui::Sand::OnAccent(), active));
			p.drawText(
				tabRect(i),
				Qt::AlignCenter,
				p.fontMetrics().elidedText(
					texts[i],
					Qt::ElideRight,
					tabRect(i).width() - Px(6)));
		}
	}
	const auto turn = _turn.value(1.);
	p.setOpacity(turn);
	if (!narrow() && head && !_tracks.empty()) {
		const auto area = mixRect();
		const auto over = _soft.to(kShuffle, (_over == kMix) ? 1. : 0.);
		PaintSign(
			p,
			QRectF(area.x() + Px(10), area.y() + Px(10), Px(22), Px(22)),
			Sign::Shuffle,
			fg,
			0.8 + 0.2 * over);
		p.setPen(Ui::Sand::Blend(sub, fg, 0.7 + 0.3 * over));
		p.setFont(Font(13, true));
		p.drawText(
			area.marginsRemoved({ Px(44), 0, Px(60), 0 }),
			Qt::AlignLeft | Qt::AlignVCenter,
			Word("Shuffle all", "Перемешать всё"));
		p.setPen(sub);
		p.setFont(Font(12));
		p.drawText(
			area.marginsRemoved({ 0, 0, Px(12), 0 }),
			Qt::AlignRight | Qt::AlignVCenter,
			QString::number(_tracks.size()));
	}
	const auto area = list();
	p.setClipRect(area.intersected(e->rect()));
	if (_tracks.empty()) {
		if (narrow()) {
			return;
		}
		p.setPen(sub);
		p.setFont(Font(13));
		p.drawText(
			area.marginsRemoved({ Px(20), 0, Px(20), Px(60) }),
			Qt::AlignCenter | Qt::TextWordWrap,
			(_tab == Tab::Chats && _loading)
				? Word("Searching...", "Ищу...")
				: !_query.isEmpty()
				? Word("Nothing is found.", "Ничего не нашёл.")
				: (_tab == Tab::Mine)
				? Word(
					"Press the plus on a track and it will be here.",
					"Нажми плюс на треке, и он появится здесь.")
				: (_tab == Tab::Chats)
				? Word("No music in the chats.", "В чатах нет музыки.")
				: Word("The queue is empty.", "Очередь пустая."));
		return;
	}
	const auto shift = int(base::SafeRound((1. - turn) * Px(12)));
	const auto step = Px(56);
	const auto till = std::min(
		(_scroll + area.height()) / step + 1,
		int(_tracks.size()));
	const auto current = Current().audio();
	const auto play = _soft.to(kPlay, _playing ? 1. : 0.);
	for (auto i = _scroll / step; i < till; ++i) {
		const auto &track = _tracks[i];
		const auto row = rowRect(i).translated(0, shift);
		if (!row.intersects(e->rect())) {
			continue;
		} else if (narrow()) {
			track.cover->wake();
			track.cover->paintSquare(p, QRect(
				(width() - Px(44)) / 2,
				row.y() + Px(6),
				Px(44),
				Px(44)), Px(12));
			continue;
		}
		PaintTrack(
			p,
			row,
			track,
			_soft.to(
				kActiveRow + int(track.document->id % 100000),
				(track.document == current) ? 1. : 0.),
			_soft.to(kOverRow + i, (i == _over) ? 1. : 0.),
			play);
	}
	_soft.start();
}

void Section::mouseMoveEvent(QMouseEvent *e) {
	const auto over = find(e->pos());
	if (_over != over) {
		_over = over;
		setCursor((over == kNone) ? style::cur_default : style::cur_pointer);
		update(list().united(mixRect()));
	}
}

void Section::leaveEventHook(QEvent *e) {
	if (_over != kNone) {
		_over = kNone;
		update(list().united(mixRect()));
	}
}

void Section::mousePressEvent(QMouseEvent *e) {
	_down = find(e->pos());
}

void Section::mouseReleaseEvent(QMouseEvent *e) {
	const auto was = std::exchange(_down, kNone);
	if (was == kNone
		|| was != find(e->pos())
		|| e->button() != Qt::LeftButton) {
		return;
	} else if (was == kMix) {
		mix();
	} else if (was <= kTabs) {
		switchTab(Tab(kTabs - was));
	} else {
		const auto &track = _tracks[was];
		if (track.document == Current().audio()) {
			Player()->playPause(kSong);
		} else {
			Player()->play(AudioMsgId(track.document, track.id));
		}
	}
}

void Section::wheelEvent(QWheelEvent *e) {
	const auto exact = (e->pixelDelta().y() != 0);
	const auto delta = exact
		? e->pixelDelta().y()
		: (e->angleDelta().y() * Px(84) / 120);
	scrollTo(_scrollTo - delta, !exact);
	_over = find(mapFromGlobal(QCursor::pos()));
	e->accept();
}

// Which window shows the music now.
[[nodiscard]] rpl::variable<Window::SessionController*> &SectionOwner() {
	static auto Result = rpl::variable<Window::SessionController*>(nullptr);
	return Result;
}

[[nodiscard]] QPointer<Section> &SectionOf(QWidget *chats) {
	static auto Result = std::map<QWidget*, QPointer<Section>>();
	return Result[chats];
}

[[nodiscard]] int &SkipOf(QWidget *chats) {
	static auto Result = std::map<QWidget*, int>();
	return Result[chats];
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

rpl::producer<bool> SectionValue(
		not_null<Window::SessionController*> controller) {
	const auto raw = controller.get();
	return SectionOwner().value(
	) | rpl::map([=](Window::SessionController *now) {
		return (now == raw);
	}) | rpl::distinct_until_changed();
}

bool SectionShown(not_null<Window::SessionController*> controller) {
	return (SectionOwner().current() == controller.get());
}

void SetSection(not_null<Window::SessionController*> controller, bool shown) {
	if (shown) {
		SectionOwner() = controller.get();
	} else if (SectionShown(controller)) {
		SectionOwner() = nullptr;
	}
}

void SetupSection(
		not_null<Ui::RpWidget*> chats,
		not_null<Window::SessionController*> controller) {
	const auto raw = chats.get();
	SectionValue(controller) | rpl::on_next([=](bool shown) {
		auto &section = SectionOf(raw);
		if (!shown) {
			if (section) {
				section->hideAnimated();
				section = nullptr;
			}
			return;
		}
		section = Ui::CreateChild<Section>(raw, controller);
		section->place(SkipOf(raw));
		section->showAnimated();
	}, chats->lifetime());
	chats->lifetime().add([=] {
		SectionOf(raw) = nullptr;
		SkipOf(raw) = 0;
	});
	controller->lifetime().add([=] {
		SetSection(controller, false);
	});
}

void PlaceSection(not_null<Ui::RpWidget*> chats, int bottomSkip) {
	SkipOf(chats) = bottomSkip;
	if (const auto section = SectionOf(chats).data()) {
		section->place(bottomSkip);
	}
}

void SetDemo(std::vector<not_null<HistoryItem*>> items) {
	DemoItems() = std::move(items);
}

void PaintNote(QPainter &p, QRect area, const QColor &color) {
	PaintSign(p, area, Sign::Note, color);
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
