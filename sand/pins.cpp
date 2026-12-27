/*
Sandgram: pinned messages as a capsule under the header. By woyd (@alacud).
License: GPL-3.0-or-later with OpenSSL exception, same as Telegram Desktop.
*/
#include "ui/effects/sand_pins.h"

#include "apiwrap.h"
#include "base/unixtime.h"
#include "core/ui_integration.h"
#include "data/data_document.h"
#include "data/data_media_types.h"
#include "data/data_session.h"
#include "data/data_shared_media.h"
#include "history/history.h"
#include "history/history_item.h"
#include "main/main_session.h"
#include "ui/dynamic_image.h"
#include "ui/effects/sand.h"
#include "ui/image/image.h"
#include "ui/painter.h"
#include "ui/text/text_options.h"
#include "styles/style_basic.h"
#include "styles/style_menu_icons.h"
#include "styles/style_widgets.h"

#include <QtCore/QLocale>
#include <QtGui/QMouseEvent>
#include <QtGui/QPainterPath>
#include <QtGui/QWheelEvent>

namespace SandPins {
namespace {

using Ui::Sand::Word;

constexpr auto kShowDuration = crl::time(180);
constexpr auto kListDuration = crl::time(240);
constexpr auto kLoadLimit = 60;

[[nodiscard]] int Px(int value) {
	return style::ConvertScale(value);
}

[[nodiscard]] QFont Font(int size, bool bold = false) {
	auto result = (bold ? st::semiboldFont : st::normalFont)->f;
	result.setPixelSize(Px(size));
	return result;
}

[[nodiscard]] int Tall() {
	return Px(40);
}

[[nodiscard]] TextWithEntities OneLine(TextWithEntities text) {
	// Only emoji are left, links and bold parts are not needed here.
	auto &list = text.entities;
	auto left = EntitiesInText();
	for (const auto &entity : list) {
		if (entity.type() == EntityType::CustomEmoji) {
			left.push_back(entity);
		}
	}
	list = std::move(left);
	for (auto &ch : text.text) {
		if (ch == '\n' || ch == '\r') {
			ch = ' ';
		}
	}
	return text;
}

void PaintLine(
		QPainter &p,
		const Ui::Text::String &text,
		int left,
		QRect area,
		int available) {
	text.draw(p, {
		.position = QPoint(
			left,
			area.y() + (area.height() - st::semiboldFont->height) / 2),
		.outerWidth = area.x() + area.width(),
		.availableWidth = available,
		.elisionLines = 1,
	});
}

void PaintBack(QPainter &p, QRect area, int radius) {
	// A quiet shadow, three lines are enough on a black background.
	auto dark = QColor(0, 0, 0, 26);
	for (auto i = 1; i != 4; ++i) {
		const auto add = Px(i);
		Ui::Sand::PaintPanel(
			p,
			area.marginsAdded({ add, add, add, add }),
			dark,
			radius + add);
	}
	Ui::Sand::PaintPanel(p, area, Ui::Sand::Panel(), radius);
}

void PaintArrow(QPainter &p, QPointF center, double turn, const QColor &color) {
	p.save();
	p.translate(center);
	p.scale(1., 1. - 2. * turn);
	auto pen = QPen(color, Px(18) / 10.);
	pen.setCapStyle(Qt::RoundCap);
	pen.setJoinStyle(Qt::RoundJoin);
	p.setPen(pen);
	p.setBrush(Qt::NoBrush);
	const auto w = Px(4) + 0.;
	p.drawPolyline(QPolygonF({
		QPointF(-w, -w / 2.),
		QPointF(0, w / 2.),
		QPointF(w, -w / 2.) }));
	p.restore();
}

[[nodiscard]] QImage RoundPicture(const QImage &original, int size) {
	const auto ratio = style::DevicePixelRatio();
	const auto side = std::min(original.width(), original.height());
	if (side <= 0) {
		return QImage();
	}
	const auto part = original.copy(
		(original.width() - side) / 2,
		(original.height() - side) / 2,
		side,
		side
	).scaled(
		size * ratio,
		size * ratio,
		Qt::IgnoreAspectRatio,
		Qt::SmoothTransformation);
	auto result = QImage(part.size(), QImage::Format_ARGB32_Premultiplied);
	result.fill(Qt::transparent);
	{
		auto p = QPainter(&result);
		p.setRenderHint(QPainter::Antialiasing);
		p.setPen(Qt::NoPen);
		p.setBrush(part);
		p.drawEllipse(result.rect());
	}
	result.setDevicePixelRatio(ratio);
	return result;
}

[[nodiscard]] QString TimeText(TimeId date) {
	const auto when = base::unixtime::parse(date);
	const auto today = QDate::currentDate();
	return (when.date() == today)
		? QLocale().toString(when.time(), QLocale::ShortFormat)
		: (when.date().addDays(1) == today)
		? Word("yesterday", "вчера")
		: QLocale().toString(
			when.date(),
			(when.date().year() == today.year()) ? u"d MMM"_q : u"dd.MM.yy"_q);
}

class List final : public Ui::RpWidget {
public:
	List(
		not_null<Ui::RpWidget*> chat,
		QRect capsule,
		not_null<Main::Session*> session,
		SparseIdsMergedSlice::Key key,
		FullMsgId current,
		Fn<void(FullMsgId)> chosen,
		Fn<void()> all);

	void close();

protected:
	void paintEvent(QPaintEvent *e) override;
	void mouseMoveEvent(QMouseEvent *e) override;
	void mousePressEvent(QMouseEvent *e) override;
	void mouseReleaseEvent(QMouseEvent *e) override;
	void wheelEvent(QWheelEvent *e) override;
	void leaveEventHook(QEvent *e) override;

private:
	struct Entry {
		FullMsgId id;
		Ui::Text::String text;
		QString time;
		QImage picture;
		const style::icon *icon = nullptr;
		bool loaded = false;
		bool pictureReady = false;
	};
	static constexpr auto kNone = -1;
	static constexpr auto kHead = -2;
	static constexpr auto kAll = -3;

	void apply(const SparseIdsMergedSlice &slice);
	void fill(Entry &entry);
	void refreshHeight();
	[[nodiscard]] double shown() const;
	[[nodiscard]] QRect card() const;
	[[nodiscard]] QRect rows() const;
	[[nodiscard]] int find(QPoint point) const;
	[[nodiscard]] int maxScroll() const;
	void setOver(int index);

	const QRect _capsule;
	const not_null<Main::Session*> _session;
	const FullMsgId _current;
	const Fn<void(FullMsgId)> _chosen;
	const Fn<void()> _all;
	std::vector<Entry> _entries;
	base::flat_set<FullMsgId> _requested;
	int _full = 0;
	int _scroll = 0;
	int _over = kNone;
	int _down = kNone;
	Ui::Animations::Simple _appear;
	Ui::Animations::Simple _tall;
	Ui::Animations::Simple _scrolling;
	Ui::Sand::Soft _soft;
	int _scrollTo = 0;
	int _tallTo = 0;
	bool _closing = false;

};

List::List(
	not_null<Ui::RpWidget*> chat,
	QRect capsule,
	not_null<Main::Session*> session,
	SparseIdsMergedSlice::Key key,
	FullMsgId current,
	Fn<void(FullMsgId)> chosen,
	Fn<void()> all)
: RpWidget(chat)
, _capsule(capsule)
, _session(session)
, _current(current)
, _chosen(std::move(chosen))
, _all(std::move(all))
, _soft([=](int) { update(card()); }) {
	setMouseTracking(true);
	setAccessibleName(Word("Pinned messages", "Закреплённые"));

	const auto width = chat->width();
	chat->sizeValue() | rpl::on_next([=](QSize size) {
		setGeometry(QRect(QPoint(), size));
		if (size.width() != width) {
			// The capsule is in another place already.
			close();
		}
	}, lifetime());

	SharedMediaMergedViewer(
		session,
		SharedMediaMergedKey(key, Storage::SharedMediaType::Pinned),
		kLoadLimit,
		0
	) | rpl::on_next([=](const SparseIdsMergedSlice &slice) {
		apply(slice);
	}, lifetime());

	session->downloaderTaskFinished() | rpl::on_next([=] {
		for (auto &entry : _entries) {
			if (entry.loaded && !entry.pictureReady) {
				fill(entry);
			}
		}
		update(card());
	}, lifetime());

	refreshHeight();
	_tall.stop();
	_appear.start([=] { update(); }, 0., 1., kListDuration, anim::easeOutQuint);
}

void List::apply(const SparseIdsMergedSlice &slice) {
	auto now = std::vector<Entry>();
	// The last one is above.
	for (auto i = slice.size(); i != 0;) {
		const auto id = slice[--i];
		const auto was = ranges::find(_entries, id, &Entry::id);
		if (was != end(_entries)) {
			now.push_back(std::move(*was));
		} else {
			now.push_back({ .id = id });
		}
		if (!now.back().loaded) {
			fill(now.back());
		}
	}
	_entries = std::move(now);
	_full = std::max(slice.fullCount().value_or(0), int(_entries.size()));
	_over = _down = kNone;
	refreshHeight();
	_scroll = _scrollTo = std::clamp(_scroll, 0, maxScroll());
	_scrolling.stop();
	update();
}

void List::fill(Entry &entry) {
	const auto id = entry.id;
	const auto item = _session->data().message(id);
	if (!item) {
		if (_requested.emplace(id).second) {
			_session->api().requestMessageData(
				_session->data().peer(id.peer),
				id.msg,
				crl::guard(this, [=] {
					const auto i = ranges::find(_entries, id, &Entry::id);
					if (i != end(_entries)
						&& _session->data().message(id)) {
						fill(*i);
						update(card());
					}
				}));
		}
		return;
	}
	const auto media = item->media();
	const auto document = media ? media->document() : nullptr;
	entry.loaded = true;
	entry.time = TimeText(item->date());
	entry.icon = !document
		? (media && media->photo()
			? &st::menuIconPhoto
			: &st::menuIconPin)
		: (document->isVoiceMessage() || document->isSong())
		? &st::menuIconSoundOn
		: &st::menuIconFile;
	entry.text.setMarkedText(
		st::semiboldTextStyle,
		OneLine(item->inReplyText()),
		Ui::DialogTextOptions(),
		Core::TextContext({
			.session = _session,
			.repaint = crl::guard(this, [=] { update(card()); }),
		}));
	entry.pictureReady = true;
	if (media
		&& media->hasReplyPreview()
		&& !media->hasSpoilerForPreview()) {
		if (const auto image = media->replyPreview()) {
			entry.picture = RoundPicture(image->original(), Px(30));
		}
		entry.pictureReady = media->replyPreviewLoaded();
	}
}

void List::refreshHeight() {
	const auto limit = std::max(
		height() - _capsule.y() - Px(90),
		Px(140));
	const auto many = (_full > int(_entries.size()));
	const auto full = Px(44)
		+ std::clamp(int(_entries.size()), 1, 7) * Px(44)
		+ (many ? Px(44) : 0)
		+ Px(6);
	const auto to = std::min(full, limit);
	if (_tallTo == to) {
		return;
	}
	const auto from = _tallTo ? _tall.value(_tallTo) : double(to);
	_tallTo = to;
	_tall.start([=] { update(); }, from, to, kShowDuration, anim::easeOutCubic);
}

double List::shown() const {
	return _appear.value(_closing ? 0. : 1.);
}

QRect List::card() const {
	const auto ratio = shown();
	const auto wide = std::min(Px(330), width() - 2 * Ui::Sand::Gap());
	const auto w = anim::interpolate(_capsule.width(), wide, ratio);
	const auto h = anim::interpolate(
		_capsule.height(),
		int(base::SafeRound(_tall.value(_tallTo))),
		ratio);
	const auto left = anim::interpolate(
		_capsule.x(),
		(width() - wide) / 2,
		ratio);
	return QRect(left, _capsule.y(), w, h);
}

QRect List::rows() const {
	const auto area = card();
	const auto many = (_full > int(_entries.size()));
	return QRect(
		area.x() + Px(6),
		area.y() + Px(44),
		area.width() - Px(12),
		std::max(area.height() - Px(50) - (many ? Px(44) : 0), 0));
}

int List::maxScroll() const {
	const auto many = (_full > int(_entries.size()));
	const auto visible = _tallTo - Px(50) - (many ? Px(44) : 0);
	return std::max(int(_entries.size()) * Px(44) - visible, 0);
}

int List::find(QPoint point) const {
	const auto area = card();
	if (!area.contains(point)) {
		return kNone;
	} else if (point.y() < area.y() + Px(44)) {
		return kHead;
	}
	const auto list = rows();
	if (list.contains(point)) {
		const auto index = (point.y() - list.y() + _scroll) / Px(44);
		return (index < int(_entries.size())) ? index : kNone;
	}
	return ((_full > int(_entries.size()))
		&& (point.y() > list.y() + list.height()))
		? kAll
		: kNone;
}

void List::setOver(int index) {
	if (_over == index) {
		return;
	}
	_over = index;
	setCursor((index != kNone) ? style::cur_pointer : style::cur_default);
	update(card());
}

void List::close() {
	if (_closing) {
		return;
	}
	_closing = true;
	setAttribute(Qt::WA_TransparentForMouseEvents);
	_appear.start([=] {
		update();
		if (!_appear.animating()) {
			crl::on_main(this, [=] { delete this; });
		}
	}, 1., 0., kShowDuration, anim::easeOutCubic);
}

void List::paintEvent(QPaintEvent *e) {
	const auto ratio = shown();
	const auto area = card();
	const auto radius = anim::interpolate(
		_capsule.height() / 2,
		Px(24),
		ratio);
	auto p = QPainter(this);
	p.setRenderHint(QPainter::Antialiasing);
	if (_closing) {
		// The capsule itself is below.
		p.setOpacity(std::min(ratio * 3., 1.));
	}
	PaintBack(p, area, radius);
	const auto body = std::clamp((ratio - 0.3) / 0.7, 0., 1.);
	if (body <= 0.) {
		return;
	}
	p.setOpacity(p.opacity() * body);
	const auto fg = Ui::Sand::Fg();
	const auto sub = Ui::Sand::Sub();

	const auto head = QRect(area.x(), area.y(), area.width(), Px(44));
	p.setFont(Font(14, true));
	p.setPen(fg);
	p.drawText(
		head.marginsRemoved({ Px(16), 0, Px(60), 0 }),
		Qt::AlignLeft | Qt::AlignVCenter,
		Word("Pinned messages", "Закреплённые"));
	p.setFont(Font(12));
	p.setPen(sub);
	if (_full > 0) {
		p.drawText(
			head.marginsRemoved({ 0, 0, Px(36), 0 }),
			Qt::AlignRight | Qt::AlignVCenter,
			QString::number(_full));
	}
	PaintArrow(
		p,
		QPointF(head.x() + head.width() - Px(20), head.y() + Px(22)),
		1.,
		(_over == kHead) ? fg : sub);

	const auto list = rows();
	if (_full > int(_entries.size())) {
		const auto all = QRect(
			list.x(),
			list.y() + list.height(),
			list.width(),
			Px(44));
		p.setFont(Font(13, true));
		p.setPen((_over == kAll) ? fg : sub);
		p.drawText(all, Qt::AlignCenter, Word("Show all", "Показать все"));
	}
	if (list.isEmpty()) {
		return;
	}
	const auto whole = p.opacity();
	p.save();
	p.setClipRect(list, Qt::IntersectClip);
	if (_entries.empty()) {
		p.setFont(Font(13));
		p.setPen(sub);
		p.drawText(list, Qt::AlignCenter, Word("Loading...", "Загрузка..."));
	}
	const auto step = Px(44);
	const auto till = std::min(
		(_scroll + list.height()) / step + 1,
		int(_entries.size()));
	for (auto i = _scroll / step; i < till; ++i) {
		const auto &entry = _entries[i];
		// The rows appear one after another.
		const auto part = _closing
			? 1.
			: std::clamp(
				(ratio - 0.35 - (i - _scroll / step) * 0.055) / 0.3,
				0.,
				1.);
		p.setOpacity(whole * part);
		const auto row = QRect(
			list.x(),
			list.y() + i * step - _scroll + int((1. - part) * Px(10)),
			list.width(),
			step - Px(2));
		const auto active = (entry.id == _current);
		if (active) {
			Ui::Sand::PaintPanel(p, row, Ui::Sand::Accent(), Px(18));
		} else if (const auto over = _soft.to(i, (_over == i) ? 1. : 0.)) {
			auto back = Ui::Sand::Hover();
			back.setAlphaF(over);
			Ui::Sand::PaintPanel(p, row, back, Px(18));
		}
		const auto main = active ? Ui::Sand::OnAccent() : fg;
		auto light = main;
		light.setAlphaF(0.55);
		const auto photo = QRect(
			row.x() + Px(6),
			row.y() + (row.height() - Px(30)) / 2,
			Px(30),
			Px(30));
		if (!entry.picture.isNull()) {
			p.drawImage(photo.topLeft(), entry.picture);
		} else {
			auto back = main;
			back.setAlphaF(0.12);
			Ui::Sand::PaintCircle(p, photo, back);
			if (entry.icon) {
				p.save();
				p.translate(QRectF(photo).center());
				p.scale(0.75, 0.75);
				entry.icon->paintInCenter(
					p,
					QRect(-photo.width() / 2, -photo.height() / 2, photo.width(), photo.height()),
					main);
				p.restore();
			}
		}
		p.setFont(Font(12));
		const auto wide = p.fontMetrics().horizontalAdvance(entry.time);
		const auto right = row.x() + row.width() - Px(12);
		p.setPen(light);
		p.drawText(
			QRect(right - wide, row.y(), wide + 1, row.height()),
			Qt::AlignLeft | Qt::AlignVCenter,
			entry.time);
		const auto left = photo.x() + photo.width() + Px(10);
		p.setPen(main);
		PaintLine(p, entry.text, left, row, right - wide - Px(10) - left);
	}
	p.restore();
	_soft.start();
}

void List::mouseMoveEvent(QMouseEvent *e) {
	setOver(find(e->pos()));
}

void List::leaveEventHook(QEvent *e) {
	setOver(kNone);
}

void List::mousePressEvent(QMouseEvent *e) {
	if (!card().contains(e->pos())) {
		close();
		return;
	}
	_down = find(e->pos());
}

void List::mouseReleaseEvent(QMouseEvent *e) {
	const auto was = std::exchange(_down, kNone);
	if (_closing
		|| was == kNone
		|| was != find(e->pos())
		|| e->button() != Qt::LeftButton) {
		return;
	} else if (was == kAll) {
		if (const auto all = _all) {
			close();
			all();
		}
	} else if (was == kHead) {
		close();
	} else {
		const auto id = _entries[was].id;
		const auto chosen = _chosen;
		close();
		chosen(id);
	}
}

void List::wheelEvent(QWheelEvent *e) {
	const auto exact = (e->pixelDelta().y() != 0);
	const auto delta = exact
		? e->pixelDelta().y()
		: (e->angleDelta().y() * Px(66) / 120);
	const auto now = std::clamp(_scrollTo - delta, 0, maxScroll());
	if (_scrollTo != now) {
		_scrollTo = now;
		const auto apply = [=] {
			_scroll = int(base::SafeRound(_scrolling.value(_scrollTo)));
			_over = find(mapFromGlobal(QCursor::pos()));
			update(card());
		};
		if (exact) {
			_scrolling.stop();
			apply();
		} else {
			_scrolling.start(apply, _scroll, now, 180, anim::easeOutCubic);
		}
	}
	e->accept();
}

} // namespace

Row::Row(QWidget *parent)
: RpWidget(parent)
, _soft([=](int) { update(); }) {
	setMouseTracking(true);
}

void Row::setUnder(QWidget *chat, Fn<void(QPainter&, QRect)> under) {
	_chat = chat;
	_under = std::move(under);
	update();
}

void Row::setContent(Ui::MessageBarContent content) {
	const auto pinned = !content.title.isEmpty() && !content.text.empty();
	if (!pinned) {
		if (_pinned) {
			_pinned = false;
			_preview = nullptr;
			_count = 0;
			relayout();
		}
		return;
	}
	auto text = OneLine(std::move(content.text));
	if (_pinned && height() && text != _text.toTextWithEntities()) {
		// The old text goes away, the new one comes from the other side.
		_textWas = std::exchange(_text, Ui::Text::String());
		_swapUp = (content.index > _index);
		_swap.stop();
		_swap.start([=] {
			update(capsule());
			if (!_swap.animating()) {
				_textWas = Ui::Text::String();
			}
		}, 0., 1., kShowDuration, anim::easeOutCubic);
	}
	_index = content.index;
	_text.setMarkedText(
		st::semiboldTextStyle,
		std::move(text),
		Ui::DialogTextOptions(),
		content.context);
	_count = content.count;
	_number = (_count > 1)
		? (QString::number(std::clamp(_count - content.index, 1, _count))
			+ Word(" of ", " из ")
			+ QString::number(_count))
		: QString();
	_preview = content.preview ? content.preview->clone() : nullptr;
	if (_preview) {
		_preview->subscribeToUpdates(crl::guard(this, [=] {
			update(capsule());
		}));
	}
	_pinned = true;
	relayout();
}

void Row::setTranslate(const QString &phrase, bool translated) {
	if (_phrase == phrase && _translated == translated) {
		return;
	}
	_phrase = phrase;
	_translated = translated;
	relayout();
}

void Row::setButton(base::unique_qptr<Ui::RpWidget> button) {
	_button = std::move(button);
	if (_button) {
		_button->setParent(this);
		_button->show();
	}
	relayout();
}

void Row::setPressed(Fn<void()> callback) {
	_press = std::move(callback);
}

void Row::setMenu(Fn<void()> callback) {
	_menu = std::move(callback);
}

void Row::setTranslatePressed(Fn<void()> callback) {
	_translatePress = std::move(callback);
}

void Row::setTranslateMenu(Fn<void()> callback) {
	_translateMenu = std::move(callback);
}

void Row::setTranslateHide(Fn<void()> callback) {
	_translateHide = std::move(callback);
}

bool Row::translateAlone() const {
	return !_pinned && !_phrase.isEmpty();
}

int Row::textWidth() const {
	const auto around = 2 * Ui::Sand::Gap()
		+ (_phrase.isEmpty() ? 0 : (Tall() + Px(7)))
		+ (_button ? (_button->width() + Px(7)) : 0);
	const auto number = _number.isEmpty()
		? 0
		: (QFontMetrics(Font(12)).horizontalAdvance(_number) + Px(9));
	const auto space = std::min(width() - around, Px(420));
	return std::max(
		std::min(
			_text.maxWidth(),
			space - Px(5 + 30 + 9 + 8 + 10 + 14) - number),
		Px(20));
}

int Row::wantedWidth() const {
	if (translateAlone()) {
		const auto text = QFontMetrics(Font(13, true)).horizontalAdvance(
			_phrase);
		return std::min(
			Px(13 + 20 + 9) + text + Px(10 + 28 + 6),
			width() - 2 * Ui::Sand::Gap());
	}
	const auto number = _number.isEmpty()
		? 0
		: (QFontMetrics(Font(12)).horizontalAdvance(_number) + Px(9));
	return Px(5 + 30 + 9)
		+ textWidth()
		+ number
		+ Px(8 + 10 + 14);
}

int Row::capsuleWidth() const {
	return int(base::SafeRound(_wide.value(_wideTo)));
}

int Row::fullWidth() const {
	return capsuleWidth()
		+ ((_pinned && !_phrase.isEmpty()) ? (Tall() + Px(7)) : 0)
		+ (_button ? (_button->width() + Px(7)) : 0);
}

QRect Row::capsule() const {
	return QRect(
		(width() - fullWidth()) / 2,
		Px(4),
		capsuleWidth(),
		Tall());
}

QRect Row::translateRect() const {
	const auto main = capsule();
	return (_pinned && !_phrase.isEmpty())
		? QRect(main.x() + main.width() + Px(7), main.y(), Tall(), Tall())
		: QRect();
}

QRect Row::hideRect() const {
	const auto main = capsule();
	return translateAlone()
		? QRect(
			main.x() + main.width() - Px(34),
			main.y() + Px(6),
			Px(28),
			Px(28))
		: QRect();
}

void Row::placeButton() {
	if (_button) {
		const auto main = capsule();
		_button->move(
			width() - main.x() - _button->width(),
			main.y() + (Tall() - _button->height()) / 2);
	}
}

void Row::relayout() {
	const auto was = height();
	const auto wasWide = _wideTo;
	_wideTo = (_pinned || translateAlone()) ? wantedWidth() : 0;
	if (was && wasWide && _wideTo && (wasWide != _wideTo)) {
		_wide.start([=] {
			placeButton();
			update();
		}, _wide.value(wasWide), _wideTo, kShowDuration, anim::easeOutCubic);
	} else if (!was || !_wideTo) {
		_wide.stop();
	}
	if (!was && _wideTo) {
		_shown.start([=] { update(); }, 0., 1., kShowDuration);
	}
	placeButton();
	resizeToWidth(width());
	update();
}

int Row::resizeGetHeight(int newWidth) {
	if (newWidth != width()) {
		crl::on_main(this, [=] {
			_wide.stop();
			_wideTo = (_pinned || translateAlone()) ? wantedWidth() : 0;
			placeButton();
			update();
		});
	}
	return (_pinned || !_phrase.isEmpty()) ? (Tall() + Px(8)) : 0;
}

void Row::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);
	if (_under && _chat) {
		const auto shift = mapTo(_chat, QPoint());
		p.save();
		p.translate(-shift);
		_under(p, e->rect().translated(shift));
		p.restore();
		Ui::Sand::PaintUnderShade(p, rect());
	}
	p.setRenderHint(QPainter::Antialiasing);
	p.setOpacity(_shown.value(1.));

	const auto main = capsule();
	const auto fg = Ui::Sand::Fg();
	const auto sub = Ui::Sand::Sub();
	const auto lighter = [&](Zone zone) {
		auto light = fg;
		light.setAlphaF(0.07
			* _soft.to(int(zone), (_over == zone) ? 1. : 0.));
		return light;
	};
	// A pressed capsule becomes a little smaller.
	const auto press = [&](Zone zone, QRect area) {
		const auto scale = 1. - 0.03
			* _soft.to(10 + int(zone), (_down == zone) ? 1. : 0., 110);
		const auto center = QRectF(area).center();
		p.translate(center);
		p.scale(scale, scale);
		p.translate(-center);
	};
	const auto guard = gsl::finally([&] { _soft.start(); });
	const auto translateIcon = [&](QRect area, const QColor &color) {
		st::menuIconTranslate.paintInCenter(p, area, color);
	};
	if (translateAlone()) {
		press(Zone::Translate, main);
		PaintBack(p, main, Tall() / 2);
		Ui::Sand::PaintPanel(p, main, lighter(Zone::Translate), Tall() / 2);
		translateIcon(
			QRect(main.x() + Px(11), main.y(), Px(24), main.height()),
			fg);
		const auto left = main.x() + Px(42);
		const auto close = hideRect();
		p.setFont(Font(13, true));
		p.setPen(fg);
		const auto wide = close.x() - Px(8) - left;
		p.drawText(
			QRect(left, main.y(), wide, main.height()),
			Qt::AlignLeft | Qt::AlignVCenter,
			p.fontMetrics().elidedText(_phrase, Qt::ElideRight, wide));
		Ui::Sand::PaintCircle(p, close, Ui::Sand::Hover());
		auto pen = QPen((_over == Zone::Hide) ? fg : sub, Px(16) / 10.);
		pen.setCapStyle(Qt::RoundCap);
		p.setPen(pen);
		const auto center = QRectF(close).center();
		const auto d = Px(4) + 0.;
		p.drawLine(center + QPointF(-d, -d), center + QPointF(d, d));
		p.drawLine(center + QPointF(d, -d), center + QPointF(-d, d));
		return;
	} else if (!_pinned) {
		return;
	}
	p.save();
	press(Zone::Pinned, main);
	PaintBack(p, main, Tall() / 2);
	Ui::Sand::PaintPanel(p, main, lighter(Zone::Pinned), Tall() / 2);
	const auto photo = QRect(main.x() + Px(5), main.y() + Px(5), Px(30), Px(30));
	const auto image = _preview ? _preview->image(photo.width()) : QImage();
	if (!image.isNull()) {
		auto path = QPainterPath();
		path.addEllipse(photo);
		p.save();
		p.setClipPath(path, Qt::IntersectClip);
		p.setRenderHint(QPainter::SmoothPixmapTransform);
		p.drawImage(photo, image);
		p.restore();
	} else {
		Ui::Sand::PaintCircle(p, photo, Ui::Sand::Hover());
		p.save();
		p.translate(QRectF(photo).center());
		p.scale(0.75, 0.75);
		st::menuIconPin.paintInCenter(
			p,
			QRect(-Px(15), -Px(15), Px(30), Px(30)),
			fg);
		p.restore();
	}
	auto left = photo.x() + photo.width() + Px(9);
	const auto arrow = main.x() + main.width() - Px(19);
	const auto number = _number.isEmpty()
		? 0
		: (QFontMetrics(Font(12)).horizontalAdvance(_number) + Px(9));
	const auto wide = std::max(arrow - Px(13) - number - left, Px(8));
	const auto swap = _swap.value(1.);
	const auto line = [&](const Ui::Text::String &text, double part, double shift) {
		p.setOpacity(_shown.value(1.) * part);
		p.setPen(fg);
		PaintLine(
			p,
			text,
			left,
			main.translated(0, int(base::SafeRound(shift * Px(14)))),
			wide);
	};
	if (swap < 1. && !_textWas.isEmpty()) {
		p.save();
		p.setClipRect(main, Qt::IntersectClip);
		const auto way = _swapUp ? -1. : 1.;
		line(_textWas, std::max(1. - swap * 1.6, 0.), way * swap);
		line(_text, swap, way * (swap - 1.));
		p.restore();
	} else {
		line(_text, 1., 0.);
	}
	p.setOpacity(_shown.value(1.));
	if (number) {
		p.setFont(Font(12));
		p.setPen(sub);
		p.drawText(
			QRect(arrow - Px(13) - number + Px(9), main.y(), number, main.height()),
			Qt::AlignLeft | Qt::AlignVCenter,
			_number);
	}
	PaintArrow(
		p,
		QPointF(arrow, main.y() + main.height() / 2.),
		0.,
		(_over == Zone::Pinned) ? fg : sub);
	p.restore();

	const auto translate = translateRect();
	if (!translate.isEmpty()) {
		const auto on = _soft.to(20, _translated ? 1. : 0., 200);
		press(Zone::Translate, translate);
		PaintBack(p, translate, Tall() / 2);
		if (on > 0.) {
			auto color = Ui::Sand::Accent();
			color.setAlphaF(on);
			Ui::Sand::PaintCircle(p, translate, color);
		}
		Ui::Sand::PaintPanel(
			p,
			translate,
			lighter(Zone::Translate),
			Tall() / 2);
		translateIcon(
			translate,
			Ui::Sand::Blend(fg, Ui::Sand::OnAccent(), on));
	}
}

auto Row::find(QPoint point) const -> Zone {
	if (hideRect().contains(point)) {
		return Zone::Hide;
	} else if (translateRect().contains(point)) {
		return Zone::Translate;
	} else if (!capsule().contains(point)) {
		return Zone::None;
	}
	return translateAlone()
		? Zone::Translate
		: _pinned
		? Zone::Pinned
		: Zone::None;
}

void Row::setOver(Zone zone) {
	if (_over != zone) {
		_over = zone;
		setCursor((zone != Zone::None)
			? style::cur_pointer
			: style::cur_default);
		update();
	}
}

void Row::mouseMoveEvent(QMouseEvent *e) {
	setOver(find(e->pos()));
}

void Row::leaveEventHook(QEvent *e) {
	setOver(Zone::None);
}

void Row::mousePressEvent(QMouseEvent *e) {
	_down = find(e->pos());
	update();
}

void Row::mouseReleaseEvent(QMouseEvent *e) {
	const auto was = std::exchange(_down, Zone::None);
	update();
	if (was == Zone::None || was != find(e->pos())) {
		return;
	}
	const auto right = (e->button() == Qt::RightButton);
	const auto callback = (was == Zone::Pinned)
		? (right ? _menu : _press)
		: (was == Zone::Hide)
		? _translateHide
		: (right ? _translateMenu : _translatePress);
	if (callback) {
		callback();
	}
}

void ShowList(
		not_null<Ui::RpWidget*> chat,
		QRect capsule,
		not_null<Main::Session*> session,
		SparseIdsMergedSlice::Key key,
		FullMsgId current,
		Fn<void(FullMsgId)> chosen,
		Fn<void()> all) {
	const auto list = Ui::CreateChild<List>(
		chat.get(),
		capsule,
		session,
		key,
		current,
		std::move(chosen),
		std::move(all));
	list->show();
	list->raise();
}

} // namespace SandPins
