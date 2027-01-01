/*
Sandgram: small moving things above a ready window.
By woyd (@alacud).
License: GPL-3.0-or-later with OpenSSL exception, same as Telegram Desktop.
*/
#include "ui/effects/sand_over.h"

#include "ui/effects/sand_liquid.h"

#include <QtCore/QElapsedTimer>
#include <QtCore/QFile>
#include <QtCore/QPointer>
#include <QtGui/QBackingStore>
#include <QtGui/QPaintEngine>
#include <QtGui/QPainter>
#include <QtGui/QWindow>
#include <QtWidgets/QWidget>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <string>
#include <typeinfo>
#include <utility>

namespace SandOver {
namespace {

// Never detaches: these are the pixels of the window itself.
[[nodiscard]] uchar *Line(const QImage &image, int y) {
	return const_cast<uchar*>(image.constScanLine(y));
}

[[nodiscard]] QRect Scaled(const QRect &rect, int ratio) {
	return QRect(rect.topLeft() * ratio, rect.size() * ratio);
}

[[nodiscard]] std::vector<Layer*> &Layers() {
	static auto Value = std::vector<Layer*>();
	return Value;
}

[[nodiscard]] std::vector<QPointer<QWidget>> &Covers() {
	static auto Value = std::vector<QPointer<QWidget>>();
	return Value;
}

} // namespace

Layer::Layer(QWidget *widget) : _widget(widget) {
	Layers().push_back(this);
}

Layer::~Layer() {
	auto &all = Layers();
	all.erase(std::remove(all.begin(), all.end(), this), all.end());
}

QImage *Layer::target() const {
#ifdef Q_OS_MAC
	// There are several pictures of one window there, they are swapped.
	return nullptr;
#else
	if (Liquid::On()) {
		// The glass is added to the window after everything.
		return nullptr;
	}
	const auto window = _widget->window();
	const auto store = window->backingStore();
	const auto device = store ? store->paintDevice() : nullptr;
	if (!device || device->devType() != QInternal::Image) {
		return nullptr;
	}
	const auto image = static_cast<QImage*>(device);
	const auto ratio = _widget->devicePixelRatioF();
	return (!image->isNull()
		&& image->depth() == 32
		&& ratio == std::floor(ratio)
		&& image->devicePixelRatio() == ratio)
		? image
		: nullptr;
#endif
}

void Layer::take(Piece &piece, const QImage &from, const QRect &part) const {
	const auto ratio = int(from.devicePixelRatio());
	const auto shift = _widget->mapTo(_widget->window(), QPoint());
	const auto whole = Scaled(piece.place.translated(shift), ratio);
	const auto take = Scaled(part.translated(shift), ratio).intersected(
		whole).intersected(from.rect());
	for (auto y = take.top(); y <= take.bottom(); ++y) {
		std::memcpy(
			piece.below.scanLine(y - whole.y()) + (take.x() - whole.x()) * 4,
			from.constScanLine(y) + take.x() * 4,
			take.width() * 4);
	}
}

void Layer::crop(std::vector<QRect> &places, const QImage &image) const {
	// While the window is resized its picture is still of the old size.
	const auto shift = _widget->mapTo(_widget->window(), QPoint());
	const auto ratio = int(image.devicePixelRatio());
	const auto inside = _widget->rect().intersected(QRect(
		-shift,
		QSize(image.width() / ratio, image.height() / ratio)));
	for (auto &place : places) {
		place = place.intersected(inside);
	}
	places.erase(std::remove_if(places.begin(), places.end(), [](QRect rect) {
		return rect.isEmpty();
	}), places.end());
}

void Layer::painted(
		QPainter &p,
		const QRegion &region,
		std::vector<QRect> places) {
	const auto image = target();
	const auto engine = p.paintEngine();
	if (!image || !engine || engine->paintDevice() != image) {
		return;
	}
	const auto ratio = int(image->devicePixelRatio());
	const auto shift = _widget->mapTo(_widget->window(), QPoint());
	if (_bits != image->constBits()
		|| _size != image->size()
		|| _shift != shift) {
		_bits = image->constBits();
		_size = image->size();
		_shift = shift;
		_pieces.clear();
	}
	crop(places, *image);
	if (_places != places) {
		_places = std::move(places);
		_pieces.clear();
	}
	if (_pieces.empty()) {
		for (const auto &place : _places) {
			_pieces.push_back({
				.place = place,
				.below = QImage(
					place.size() * ratio,
					QImage::Format_RGB32),
			});
		}
	}
	for (auto &piece : _pieces) {
		if (!region.intersects(piece.place)) {
			continue;
		}
		for (const auto &rect : region) {
			const auto part = rect.intersected(piece.place);
			if (!part.isEmpty()) {
				take(piece, *image, part);
			}
		}
		if (!piece.ready) {
			piece.ready = QRegion(piece.place).subtracted(region).isEmpty();
		}
	}
}

bool Layer::frame(
		std::vector<QRect> places,
		const std::function<void(QPainter &)> &paint) {
	const auto image = target();
	const auto window = _widget->window();
	const auto handle = window->windowHandle();
	if (!image || !handle) {
		return false;
	}
	const auto shift = _widget->mapTo(window, QPoint());
	crop(places, *image);

	auto good = (_bits == image->constBits())
		&& (_size == image->size())
		&& (_shift == shift)
		&& (_pieces.size() == _places.size());
	for (const auto &piece : _pieces) {
		good = good && piece.ready;
	}
	if (!good) {
		// The window is new, once it is painted as a whole.
		_places = std::move(places);
		_pieces.clear();
		_widget->update();
		return true;
	}
	const auto ratio = int(image->devicePixelRatio());
	auto changed = QRegion();
	for (const auto &piece : _pieces) {
		const auto whole = piece.place.translated(shift);
		const auto to = Scaled(whole, ratio);
		for (auto y = 0; y != to.height(); ++y) {
			std::memcpy(
				Line(*image, to.y() + y) + to.x() * 4,
				piece.below.constScanLine(y),
				to.width() * 4);
		}
		changed += whole;
	}
	_places = std::move(places);
	_pieces.resize(_places.size());
	auto clip = QRegion();
	for (auto i = 0; i != int(_places.size()); ++i) {
		auto &piece = _pieces[i];
		piece.place = _places[i];
		if (piece.below.size() != piece.place.size() * ratio) {
			piece.below = QImage(
				piece.place.size() * ratio,
				QImage::Format_RGB32);
		}
		take(piece, *image, piece.place);
		piece.ready = true;
		clip += piece.place;
	}
	if (!clip.isEmpty()) {
		auto p = QPainter(image);
		p.translate(shift);
		p.setClipRegion(clip);
		paint(p);
		changed += clip.translated(shift);
	}
	if (!changed.isEmpty()) {
		window->backingStore()->flush(changed, handle);
	}
	return true;
}

void Below::take() {
	const auto parent = _widget->parentWidget();
	if (Covered(parent, _widget)) {
		_wait = true;
		return;
	}
	grab();
}

void Below::ready() {
	if (std::exchange(_wait, false)) {
		grab();
	}
}

void Below::grab() {
	const auto parent = _widget->parentWidget();
	const auto ratio = parent->devicePixelRatioF();
	_image = QImage(
		(QSizeF(parent->size()) * ratio).toSize(),
		QImage::Format_RGB32);
	if (_image.isNull()) {
		return;
	}
	_image.setDevicePixelRatio(ratio);
	_image.fill(Qt::black);
	auto p = QPainter(&_image);
	parent->render(&p, QPoint(), QRegion(), QWidget::DrawWindowBackground);
	const auto children = parent->children();
	for (const auto object : children) {
		if (!object->isWidgetType()) {
			continue;
		}
		const auto child = static_cast<QWidget*>(object);
		const auto over = std::any_of(
			Layers().begin(),
			Layers().end(),
			[&](Layer *layer) { return layer->_widget == child; });
		if (child != _widget
			&& !over
			&& child->isVisible()
			&& !child->isWindow()) {
			child->render(
				&p,
				child->pos(),
				QRegion(),
				QWidget::DrawChildren);
		}
	}
	_widget->setAttribute(Qt::WA_OpaquePaintEvent);
}

void Below::forget() {
	_wait = false;
	if (!_image.isNull()) {
		_image = QImage();
		_widget->setAttribute(Qt::WA_OpaquePaintEvent, false);
	}
}

void Below::paint(QPainter &p, const QRect &clip) const {
	if (!_image.isNull()) {
		Liquid::Cover(p, _widget->rect());
		const auto ratio = _image.devicePixelRatio();
		p.drawImage(QRectF(clip), _image, QRectF(
			clip.x() * ratio,
			clip.y() * ratio,
			clip.width() * ratio,
			clip.height() * ratio));
	}
}

void Cover(QWidget *widget) {
	auto &all = Covers();
	all.erase(std::remove_if(all.begin(), all.end(), [&](const auto &one) {
		return !one || one == widget;
	}), all.end());
	all.push_back(widget);
}

bool Covered(QWidget *inside, QWidget *except) {
	const auto window = inside->window();
	const auto &all = Covers();
	return std::any_of(all.begin(), all.end(), [&](const auto &one) {
		return one
			&& one != except
			&& one->isVisible()
			&& one->window() == window;
	});
}

namespace {

struct CostRow {
	qint64 spent = 0;
	int count = 0;
};
struct CostNow {
	std::string name;
	qint64 from = 0;
	qint64 inner = 0;
};

[[nodiscard]] const QString &CostFile() {
	static const auto Value = qEnvironmentVariable("SANDGRAM_COST");
	return Value;
}

struct CostState {
	std::map<std::string, CostRow> rows;
	std::vector<CostNow> stack;
	QElapsedTimer clock;
	qint64 written = 0;
};

[[nodiscard]] CostState &Costs() {
	static auto Value = CostState();
	return Value;
}

} // namespace

Cost::Cost(const QObject *receiver, int type) {
	if (CostFile().isEmpty()) {
		return;
	}
	auto &state = Costs();
	if (!state.clock.isValid()) {
		state.clock.start();
	}
	_counted = true;
	state.stack.push_back({
		.name = std::string(typeid(*receiver).name())
			+ ' '
			+ std::to_string(type),
		.from = state.clock.nsecsElapsed(),
	});
}

Cost::~Cost() {
	if (!_counted) {
		return;
	}
	auto &state = Costs();
	const auto now = state.clock.nsecsElapsed();
	const auto done = std::move(state.stack.back());
	state.stack.pop_back();
	const auto whole = now - done.from;
	auto &row = state.rows[done.name];
	row.spent += whole - done.inner;
	++row.count;
	if (!state.stack.empty()) {
		state.stack.back().inner += whole;
		return;
	} else if (now - state.written < 4000000000LL) {
		return;
	}
	auto list = std::vector<std::pair<std::string, CostRow>>(
		state.rows.begin(),
		state.rows.end());
	std::sort(list.begin(), list.end(), [](const auto &a, const auto &b) {
		return a.second.spent > b.second.spent;
	});
	auto file = QFile(CostFile());
	if (file.open(QIODevice::Append)) {
		const auto seconds = (now - state.written) / 1000000000.;
		file.write("COST at " + QByteArray::number(now / 1000000000) + '\n');
		for (auto i = 0; i != std::min(int(list.size()), 14); ++i) {
			const auto &[name, one] = list[i];
			file.write(QByteArray::number(one.spent / 10000000. / seconds, 'f', 1)
				+ "% "
				+ QByteArray::number(one.count / seconds, 'f', 0)
				+ "/s "
				+ QByteArray(name.data(), int(name.size()))
				+ '\n');
		}
	}
	state.rows.clear();
	state.written = state.clock.nsecsElapsed();
}

QRegion Above(QWidget *widget) {
	auto result = QRegion();
	auto child = widget;
	while (!child->isWindow() && child->parentWidget()) {
		const auto parent = child->parentWidget();
		auto above = false;
		for (const auto object : parent->children()) {
			if (object == child) {
				above = true;
			} else if (above && object->isWidgetType()) {
				const auto other = static_cast<QWidget*>(object);
				const auto same = std::any_of(
					Layers().begin(),
					Layers().end(),
					[&](Layer *layer) { return layer->_widget == other; });
				if (other->isVisible() && !other->isWindow() && !same) {
					const auto shift = widget->mapFrom(
						parent,
						other->pos());
					result += other->mask().isEmpty()
						? QRegion(QRect(shift, other->size()))
						: other->mask().translated(shift);
				}
			}
		}
		child = parent;
	}
	const auto window = widget->window();
	for (const auto layer : Layers()) {
		const auto other = layer->_widget;
		if (other != widget
			&& other->isVisible()
			&& other->window() == window) {
			const auto shift = widget->mapFrom(
				window,
				other->mapTo(window, QPoint()));
			for (const auto &place : layer->_places) {
				result += place.translated(shift);
			}
		}
	}
	return result;
}

} // namespace SandOver
