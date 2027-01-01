/*
Sandgram: the Liquid Glass mode.
By woyd (@alacud).
License: GPL-3.0-or-later with OpenSSL exception, same as Telegram Desktop.
*/
#include "ui/effects/sand_liquid.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QDateTime>
#include <QtCore/QElapsedTimer>
#include <QtCore/QEvent>
#include <QtCore/QFileInfo>
#include <QtCore/QPointer>
#include <QtCore/QSettings>
#include <QtCore/QThreadPool>
#include <QtCore/QTimer>
#include <QtGui/QBackingStore>
#include <QtGui/QGuiApplication>
#include <QtGui/QImage>
#include <QtGui/QImageReader>
#include <QtGui/QMouseEvent>
#include <QtGui/QPaintEngine>
#include <QtGui/QPainter>
#include <QtGui/QPaintEvent>
#include <QtGui/QPalette>
#include <QtGui/QRegion>
#include <QtGui/QScreen>
#include <QtGui/QWindow>
#include <QtWidgets/QWidget>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <map>
#include <memory>
#include <tuple>
#include <unordered_map>
#include <vector>

#if defined(_M_X64) || defined(__SSE2__)
#define SAND_SSE
#include <emmintrin.h>
#endif

namespace Liquid {
namespace {

constexpr auto kSmall = 160; // The width of the blurred desktop picture.
constexpr auto kDropMs = 520;
constexpr auto kOpenMs = 900;

[[nodiscard]] QSettings Stored() {
	return QSettings(QStringLiteral("woyd"), QStringLiteral("Sandgram"));
}

[[nodiscard]] bool &WeakState() {
	static auto Value = false;
	return Value;
}

[[nodiscard]] bool &RippleState() {
	static auto Value = Stored().value(
		QStringLiteral("liquidRipples"),
		true).toBool();
	return Value;
}

[[nodiscard]] QRgb *Row(const QImage &image, int y) {
	// Never detaches: these are the pixels of the window itself.
	return reinterpret_cast<QRgb*>(
		const_cast<uchar*>(image.constScanLine(y)));
}

// The pixels of the window while it is painted, null for any other picture.
[[nodiscard]] QImage *Target(QWidget *widget) {
	const auto store = widget->window()->backingStore();
	const auto device = store ? store->paintDevice() : nullptr;
	if (!device || device->devType() != QInternal::Image) {
		return nullptr;
	}
	const auto image = static_cast<QImage*>(device);
	return (!image->isNull() && image->depth() == 32) ? image : nullptr;
}

// ---------------------------------------------------------------- Desktop

struct Color {
	float r = 0.f;
	float g = 0.f;
	float b = 0.f;
};

struct Wall {
	int width = 0;
	int height = 0;
	std::vector<Color> data;
};

[[nodiscard]] QString WallPath() {
	const auto own = qEnvironmentVariable("SANDGRAM_WALL");
	if (!own.isEmpty()) {
		return own;
	}
#ifdef Q_OS_WIN
	// Windows keeps the ready picture there, slide shows are there as well.
	const auto ready = qEnvironmentVariable("APPDATA")
		+ QStringLiteral("/Microsoft/Windows/Themes/TranscodedWallpaper");
	const auto path = QSettings(
		QStringLiteral("HKEY_CURRENT_USER\\Control Panel\\Desktop"),
		QSettings::NativeFormat).value(
			QStringLiteral("WallPaper")).toString();
	if (path.isEmpty()) {
		return QString();
	}
	return QFileInfo::exists(ready) ? ready : path;
#else
	return QString();
#endif
}

[[nodiscard]] QColor WallColor() {
#ifdef Q_OS_WIN
	const auto list = QSettings(
		QStringLiteral("HKEY_CURRENT_USER\\Control Panel\\Colors"),
		QSettings::NativeFormat).value(
			QStringLiteral("Background")).toString().split(' ');
	if (list.size() == 3) {
		return QColor(list[0].toInt(), list[1].toInt(), list[2].toInt());
	}
#endif
	return QColor(38, 58, 96);
}

[[nodiscard]] QString WallMark(const QString &path) {
	return path.isEmpty()
		? WallColor().name()
		: (path + QFileInfo(path).lastModified().toString(Qt::ISODateWithMs));
}

void Blur(Wall &wall, int radius) {
	const auto w = wall.width;
	const auto h = wall.height;
	auto line = std::vector<Color>(std::max(w, h));
	const auto pass = [&](int count, auto &&at) {
		const auto clamp = [&](int i) { return std::clamp(i, 0, count - 1); };
		auto sum = Color();
		const auto add = [&](const Color &c, float k) {
			sum.r += c.r * k;
			sum.g += c.g * k;
			sum.b += c.b * k;
		};
		for (auto i = -radius; i <= radius; ++i) {
			add(at(clamp(i)), 1.f);
		}
		const auto k = 1.f / (2 * radius + 1);
		for (auto i = 0; i != count; ++i) {
			line[i] = { sum.r * k, sum.g * k, sum.b * k };
			add(at(clamp(i + radius + 1)), 1.f);
			add(at(clamp(i - radius)), -1.f);
		}
		for (auto i = 0; i != count; ++i) {
			at(i) = line[i];
		}
	};
	for (auto y = 0; y != h; ++y) {
		pass(w, [&](int i) -> Color& { return wall.data[y * w + i]; });
	}
	for (auto x = 0; x != w; ++x) {
		pass(h, [&](int i) -> Color& { return wall.data[i * w + x]; });
	}
}

// Any picture becomes calm and dark enough for white letters on it, with
// its own colors. For a light theme it is the same for its negative.
void Tone(Wall &wall, bool light) {
	auto mean = 0.f;
	const auto gray = [](const Color &c) {
		return c.r * 0.3f + c.g * 0.59f + c.b * 0.11f;
	};
	if (light) {
		for (auto &c : wall.data) {
			c = { 1.f - c.r, 1.f - c.g, 1.f - c.b };
		}
	}
	for (const auto &c : wall.data) {
		mean += gray(c);
	}
	mean /= std::max(int(wall.data.size()), 1);
	const auto target = light ? 0.09f : 0.165f;
	const auto gain = std::min(target / std::max(mean, 0.02f), 1.8f);
	const auto most = light ? 0.2f : 0.34f;
	for (auto &c : wall.data) {
		const auto l = gray(c);
		const auto rich = [&](float v) {
			return std::max(l + (v - l) * 1.35f, 0.f) * gain;
		};
		c = { rich(c.r), rich(c.g), rich(c.b) };
		// Only the brightness is limited, so orange does not become green.
		const auto top = std::max({ c.r, c.g, c.b, 0.001f });
		const auto k = most * (1.f - std::exp(-top / most)) / top;
		c = { c.r * k, c.g * k, c.b * k };
	}
}

[[nodiscard]] Wall ReadWall(const QString &path, QColor color, bool light) {
	auto image = QImage();
	if (!path.isEmpty()) {
		auto reader = QImageReader(path);
		reader.setDecideFormatFromContent(true);
		reader.setAutoTransform(true);
		const auto size = reader.size();
		if (size.isValid()) {
			// JPEG is read small at once, it takes some milliseconds.
			reader.setScaledSize(size.scaled(
				kSmall * 2,
				kSmall * 2,
				Qt::KeepAspectRatioByExpanding));
		}
		image = reader.read();
	}
	auto result = Wall();
	if (image.isNull()) {
		// One color: a soft light from above.
		result.width = kSmall;
		result.height = kSmall * 9 / 16;
		for (auto y = 0; y != result.height; ++y) {
			for (auto x = 0; x != result.width; ++x) {
				const auto dx = (x / float(result.width) - 0.62f) * 1.5f;
				const auto dy = (y / float(result.height) + 0.1f) * 1.1f;
				const auto k = 0.35f
					+ 1.1f * std::exp(-(dx * dx + dy * dy) * 2.2f);
				result.data.push_back({
					float(color.redF()) * k,
					float(color.greenF()) * k,
					float(color.blueF()) * k });
			}
		}
	} else {
		image = image.scaled(
			kSmall,
			std::max(kSmall * image.height() / image.width(), 1),
			Qt::IgnoreAspectRatio,
			Qt::SmoothTransformation
		).convertToFormat(QImage::Format_RGB32);
		result.width = image.width();
		result.height = image.height();
		for (auto y = 0; y != result.height; ++y) {
			const auto line = Row(image, y);
			for (auto x = 0; x != result.width; ++x) {
				result.data.push_back({
					qRed(line[x]) / 255.f,
					qGreen(line[x]) / 255.f,
					qBlue(line[x]) / 255.f });
			}
		}
	}
	for (auto i = 0; i != 3; ++i) {
		Blur(result, 4);
	}
	Tone(result, light);
	return result;
}

// The picture of a whole screen, twice smaller: a moved or resized window
// only looks at another part of it.
[[nodiscard]] QImage Spread(const Wall &wall, QSize screen) {
	const auto w = std::max((screen.width() + 1) / 2, 1);
	const auto h = std::max((screen.height() + 1) / 2, 1);
	auto result = QImage(w, h, QImage::Format_RGB32);
	// As the desktop itself does it: the whole screen is filled.
	const auto scale = std::min(
		wall.width / float(w),
		wall.height / float(h));
	const auto left = (wall.width - w * scale) / 2.f;
	const auto top = (wall.height - h * scale) / 2.f;
	auto seed = 1u;
	for (auto y = 0; y != h; ++y) {
		const auto fy = std::clamp(
			top + (y + 0.5f) * scale - 0.5f,
			0.f,
			wall.height - 1.001f);
		const auto y0 = int(fy);
		const auto y1 = std::min(y0 + 1, wall.height - 1);
		const auto ky = fy - y0;
		const auto a = wall.data.data() + y0 * wall.width;
		const auto b = wall.data.data() + y1 * wall.width;
		const auto line = Row(result, y);
		for (auto x = 0; x != w; ++x) {
			const auto fx = std::clamp(
				left + (x + 0.5f) * scale - 0.5f,
				0.f,
				wall.width - 1.001f);
			const auto x0 = int(fx);
			const auto x1 = std::min(x0 + 1, wall.width - 1);
			const auto kx = fx - x0;
			// A little noise, otherwise dark colors go in steps.
			seed = seed * 1664525u + 1013904223u;
			const auto noise = float(seed >> 24) / 256.f;
			const auto mix = [&](float Color::*part) {
				const auto up = a[x0].*part + (a[x1].*part - a[x0].*part) * kx;
				const auto down = b[x0].*part + (b[x1].*part - b[x0].*part) * kx;
				return std::min(int((up + (down - up) * ky) * 255.f + noise), 255);
			};
			line[x] = qRgb(mix(&Color::r), mix(&Color::g), mix(&Color::b));
		}
	}
	return result;
}

// ------------------------------------------------------------------ Glass

// What the round border of a piece of glass does with every pixel. It
// depends only on the size, so the pieces move for free.
struct Rim {
	struct Dot {
		qint16 x = 0; // Where the light comes from, in halves.
		qint16 y = 0;
		quint8 light = 0;
		quint8 part = 0; // How much of the pixel is glass.
	};
	struct Line {
		int from = 0; // The first pixel of the glass in the row.
		int left = 0; // The dots at the left end before the flat part.
		int right = 0; // The first dot of the right end.
		int till = 0;
		int first = 0; // Of the left end in the list.
		int second = 0;
	};
	std::vector<Dot> dots;
	std::vector<Line> lines;
	int used = 0;
};

using RimKey = std::array<int, 7>;

[[nodiscard]] Rim MakeRim(const RimKey &key, bool flat) {
	const auto w = key[0];
	const auto h = key[1];
	const auto ratio = key[6] / 100.;
	const auto edge = std::max(
		flat ? 2. : std::min({ 15. * ratio, w / 2., h / 2. }),
		1.);
	auto result = Rim();
	result.lines.resize(h);
	const auto dot = [&](int x, int y) {
		const auto px = x + 0.5;
		const auto py = y + 0.5;
		const auto r = double((py < h / 2.)
			? ((px < w / 2.) ? key[2] : key[3])
			: ((px < w / 2.) ? key[4] : key[5]));
		const auto cx = std::abs(px - w / 2.) - w / 2. + r;
		const auto cy = std::abs(py - h / 2.) - h / 2. + r;
		const auto sx = (px < w / 2.) ? -1. : 1.;
		const auto sy = (py < h / 2.) ? -1. : 1.;
		auto nx = 0., ny = 0., deep = 0.;
		if (cx > 0. && cy > 0.) {
			const auto length = std::max(std::hypot(cx, cy), 0.001);
			nx = sx * cx / length;
			ny = sy * cy / length;
			deep = r - length;
		} else if (cx > cy) {
			nx = sx;
			deep = r - cx;
		} else {
			ny = sy;
			deep = r - cy;
		}
		const auto u = std::clamp(1. - deep / edge, 0., 1.);
		const auto bend = flat ? 0. : (u * u * u * 110. * ratio);
		// The light is from the left top, a weaker one is opposite.
		const auto side = nx * -0.55 + ny * -0.835;
		const auto up = std::max(side, 0.);
		const auto down = std::max(-side, 0.);
		const auto thin = std::clamp(1.35 - std::abs(deep - 0.75 * ratio)
			/ (0.75 * ratio), 0., 1.);
		const auto light = thin * (14. + 92. * up * up + 44. * down * down * down)
			+ (flat ? 0. : (u * u * 9.));
		return Rim::Dot{
			.x = qint16(std::lround(nx * bend / 2.)),
			.y = qint16(std::lround(ny * bend / 2.)),
			.light = quint8(std::clamp(light, 0., 255.)),
			.part = quint8(std::clamp(deep + 0.5, 0., 1.) * 255.),
		};
	};
	const auto big = int(std::ceil(edge));
	for (auto y = 0; y != h; ++y) {
		const auto vertical = std::min(y, h - 1 - y);
		const auto reach = [&](int radius) {
			return (vertical < big)
				? ((w + 1) / 2)
				: std::clamp(std::max(big, radius), 0, (w + 1) / 2);
		};
		const auto top = (y < h / 2.);
		auto &line = result.lines[y];
		line.from = 0;
		line.left = (vertical < std::max(top ? key[2] : key[4], big))
			? reach(top ? key[2] : key[4])
			: reach(0);
		line.right = w - ((vertical < std::max(top ? key[3] : key[5], big))
			? reach(top ? key[3] : key[5])
			: reach(0));
		line.right = std::max(line.right, line.left);
		line.till = w;
		line.first = int(result.dots.size());
		for (auto x = 0; x != line.left; ++x) {
			result.dots.push_back(dot(x, y));
		}
		line.second = int(result.dots.size());
		for (auto x = line.right; x != w; ++x) {
			result.dots.push_back(dot(x, y));
		}
	}
	return result;
}

[[nodiscard]] const Rim &RimFor(const RimKey &key) {
	static auto Flat = false;
	static auto All = std::map<RimKey, Rim>();
	static auto Turn = 0;
	static auto Dots = size_t(0);
	if (Flat != WeakState()) {
		Flat = WeakState();
		All.clear();
		Dots = 0;
	}
	auto i = All.find(key);
	if (i == end(All)) {
		if (Dots > 1200000 || All.size() > 400) {
			// Sizes of animations are not needed any more.
			for (auto j = begin(All); j != end(All);) {
				if (Turn - j->second.used > 5000) {
					Dots -= j->second.dots.size();
					j = All.erase(j);
				} else {
					++j;
				}
			}
		}
		i = All.emplace(key, MakeRim(key, Flat)).first;
		Dots += i->second.dots.size();
	}
	i->second.used = ++Turn;
	return i->second;
}

enum class Kind {
	Plain,
	Glass,
	Photo,
	Again,
	Clear,
};

struct Shape {
	Kind kind = Kind::Plain;
	QRect rect; // In the pixels of the window.
	QRect clip;
	RimKey key = {};
	int part = 256; // While something is half transparent.
};

// What a widget has painted stays with it until this place is painted once
// more. So a part that is painted alone still knows the glass it lies on.
struct Piece {
	Kind kind = Kind::Plain;
	QRectF rect; // In the widget.
	QRectF clip;
	Corners corners;
	double opacity = 1.;
};

struct Owner {
	QPointer<QWidget> widget;
	QRect dirty; // What is painted now.
	std::vector<Piece> pieces;
	double whole = -1.; // The radius, if all of it is glass.
};

[[nodiscard]] std::unordered_map<const QWidget*, Owner> &Owners() {
	static auto Value = std::unordered_map<const QWidget*, Owner>();
	return Value;
}

// Is it a picture of a window with glass, it may be replaced at any time.
[[nodiscard]] bool Known(const QPaintDevice *device);

struct Access : QWidget {
	// It is set right before a widget is painted.
	[[nodiscard]] static QPaintDevice *Device(const QWidget *widget) {
		return (widget->*(&Access::redirected))(nullptr);
	}
};

void Painted(QWidget *widget, const QRegion &region) {
	auto &all = Owners();
	// It lies above the other widgets of the window and covers them.
	const auto over = widget->testAttribute(Qt::WA_OpaquePaintEvent)
		&& widget->property("sandOver").toBool();
	auto i = all.find(widget);
	if (i == all.end()) {
		if (!over) {
			return;
		}
		i = all.emplace(widget, Owner{ .widget = widget }).first;
	}
	const auto device = Access::Device(widget);
	if (!device || !Known(device)) {
		// Someone takes a picture of it, nothing has changed.
		return;
	}
	auto &owner = i->second;
	owner.dirty = region.boundingRect();
	if (owner.widget != widget) {
		// Another widget at the same address.
		owner.widget = widget;
		owner.pieces.clear();
		owner.whole = -1.;
	}
	owner.pieces.erase(std::remove_if(
		owner.pieces.begin(),
		owner.pieces.end(),
		[&](const Piece &piece) {
			// A part inside of a larger piece may be painted without it.
			const auto inside = piece.rect.contains(QRectF(owner.dirty))
				&& (piece.rect.width() * piece.rect.height()
					> 1.02 * owner.dirty.width() * owner.dirty.height());
			return !inside
				&& region.intersects(piece.rect.toAlignedRect());
		}), owner.pieces.end());
	if (over && std::none_of(
			owner.pieces.begin(),
			owner.pieces.end(),
			[](const Piece &piece) { return piece.kind == Kind::Clear; })) {
		owner.pieces.insert(owner.pieces.begin(), {
			.kind = Kind::Clear,
			.rect = QRectF(widget->rect()),
			.clip = QRectF(widget->rect()),
		});
	}
}

[[nodiscard]] int &Paused() {
	static auto Value = 0;
	return Value;
}

void Add(
		QPainter &p,
		Kind kind,
		const QRectF &rect,
		const Corners &corners) {
	const auto engine = Paused() ? nullptr : p.paintEngine();
	const auto device = engine ? engine->paintDevice() : nullptr;
	if (!device
		|| !p.device()
		|| p.device()->devType() != QInternal::Widget
		|| !Known(device)) {
		return;
	}
	const auto widget = static_cast<QWidget*>(p.device());
	const auto transform = p.deviceTransform();
	if (transform.type() > QTransform::TxScale || transform.m11() <= 0.) {
		return;
	}
	const auto ratio = widget->devicePixelRatioF();
	const auto shift = QPointF(widget->mapTo(widget->window(), QPoint()));
	const auto local = [&](const QRectF &value) {
		const auto place = transform.mapRect(value);
		return QRectF(
			place.topLeft() / ratio - shift,
			place.size() / ratio);
	};
	const auto scale = transform.m11() / ratio;
	auto piece = Piece{
		.kind = kind,
		.rect = local(rect),
		.corners = {
			corners.topLeft * scale,
			corners.topRight * scale,
			corners.bottomLeft * scale,
			corners.bottomRight * scale,
		},
		.opacity = std::clamp(p.opacity(), 0., 1.),
	};
	piece.clip = piece.rect;
	auto &owner = Owners()[widget];
	if (owner.widget != widget) {
		owner.widget = widget;
		owner.dirty = widget->rect();
		owner.pieces.clear();
		owner.whole = -1.;
	}
	if (p.hasClipping()) {
		// A clip of what is painted now is not a part of the shape.
		const auto clip = local(p.clipBoundingRect());
		const auto wide = clip.adjusted(-1., -1., 1., 1.);
		if (!wide.contains(QRectF(owner.dirty).intersected(piece.rect))) {
			piece.clip = piece.rect.intersected(clip);
			if (piece.clip.isEmpty()) {
				return;
			}
		}
	}
	if (owner.pieces.size() > 500) {
		// A long list, only what is seen is needed.
		const auto seen = QRectF(widget->visibleRegion().boundingRect());
		owner.pieces.erase(std::remove_if(
			owner.pieces.begin(),
			owner.pieces.end(),
			[&](const Piece &one) {
				return !one.rect.intersects(seen);
			}), owner.pieces.end());
	}
	const auto same = [](double a, double b) {
		return std::abs(a - b) < 0.01;
	};
	for (auto &one : owner.pieces) {
		if (one.kind == piece.kind
			&& one.rect == piece.rect
			&& same(one.corners.topLeft, piece.corners.topLeft)
			&& same(one.corners.topRight, piece.corners.topRight)
			&& same(one.corners.bottomLeft, piece.corners.bottomLeft)
			&& same(one.corners.bottomRight, piece.corners.bottomRight)) {
			// It was here all the time, in the same order.
			one.clip = piece.clip;
			one.opacity = piece.opacity;
			return;
		}
	}
	owner.pieces.push_back(piece);
}

// All shapes of the part of a window, those that are above are later.
void Gather(
		const QWidget *widget,
		QPoint shift,
		QRect clip,
		double ratio,
		std::vector<Shape> &to) {
	const auto &all = Owners();
	const auto i = all.find(widget);
	if (i != all.end() && i->second.widget == widget) {
		const auto pixels = [&](const QRectF &rect) {
			const auto left = (rect.left() + shift.x()) * ratio;
			const auto top = (rect.top() + shift.y()) * ratio;
			const auto right = (rect.right() + shift.x()) * ratio;
			const auto bottom = (rect.bottom() + shift.y()) * ratio;
			return QRect(
				QPoint(int(std::lround(left)), int(std::lround(top))),
				QPoint(
					int(std::lround(right)) - 1,
					int(std::lround(bottom)) - 1));
		};
		const auto bounds = pixels(QRectF(clip.translated(-shift)));
		const auto add = [&](const Piece &piece) {
			const auto rect = pixels(piece.rect);
			const auto inside = pixels(piece.clip).intersected(
				rect).intersected(bounds);
			if (inside.isEmpty()) {
				return;
			}
			const auto most = std::min(rect.width(), rect.height()) / 2;
			const auto round = [&](double radius) {
				return std::clamp(int(std::lround(radius * ratio)), 0, most);
			};
			to.push_back({
				.kind = piece.kind,
				.rect = rect,
				.clip = inside,
				.key = {
					rect.width(),
					rect.height(),
					round(piece.corners.topLeft),
					round(piece.corners.topRight),
					round(piece.corners.bottomLeft),
					round(piece.corners.bottomRight),
					int(std::lround(ratio * 100.)),
				},
				.part = int(piece.opacity * 256.),
			});
		};
		if (const auto r = i->second.whole; r >= 0.) {
			add({
				.kind = Kind::Glass,
				.rect = QRectF(widget->rect()),
				.clip = QRectF(widget->rect()),
				.corners = { r, r, r, r },
			});
		}
		for (const auto &piece : i->second.pieces) {
			add(piece);
		}
	}
	const auto &children = widget->children();
	for (const auto object : children) {
		if (!object->isWidgetType()) {
			continue;
		}
		const auto child = static_cast<const QWidget*>(object);
		if (child->isHidden() || child->isWindow()) {
			continue;
		}
		const auto place = child->geometry().translated(shift);
		const auto inside = place.intersected(clip);
		if (!inside.isEmpty()) {
			Gather(child, place.topLeft(), inside, ratio, to);
		}
	}
}

// The light is added the way two projectors shine on one screen: white
// stays white and black takes all. Alpha is for menus with round corners.
void Blend(
		QRgb *to,
		const QRgb *light,
		int count,
		bool negative,
		bool solid) {
	auto i = 0;
#ifdef SAND_SSE
	const auto zero = _mm_setzero_si128();
	const auto half = _mm_set1_epi16(128);
	const auto invert = negative ? _mm_set1_epi32(0x00FFFFFF) : zero;
	const auto color = _mm_set1_epi32(0x00FFFFFF);
	const auto black = _mm_set1_epi32(int(0xFF000000));
	const auto white = _mm_set1_epi32(-1);
	const auto fill = solid ? black : zero;
	for (; i + 4 <= count; i += 4) {
		const auto was = _mm_loadu_si128(
			reinterpret_cast<const __m128i*>(to + i));
		const auto add = _mm_and_si128(_mm_loadu_si128(
			reinterpret_cast<const __m128i*>(light + i)), color);
		const auto d = _mm_or_si128(_mm_xor_si128(was, invert), fill);
		// Most of the interface is clean black or clean white.
		if (_mm_movemask_epi8(_mm_cmpeq_epi32(d, black)) == 0xFFFF) {
			_mm_storeu_si128(
				reinterpret_cast<__m128i*>(to + i),
				_mm_xor_si128(_mm_or_si128(add, black), invert));
			continue;
		} else if (_mm_movemask_epi8(_mm_cmpeq_epi32(d, white)) == 0xFFFF) {
			continue;
		}
		const auto one = [&](__m128i a, __m128i b) {
			// a + b * (alpha - a) / 255
			const auto alpha = _mm_shufflehi_epi16(
				_mm_shufflelo_epi16(a, 0xFF),
				0xFF);
			auto x = _mm_add_epi16(
				_mm_mullo_epi16(b, _mm_subs_epu16(alpha, a)),
				half);
			x = _mm_srli_epi16(_mm_add_epi16(x, _mm_srli_epi16(x, 8)), 8);
			return _mm_add_epi16(a, x);
		};
		const auto low = one(
			_mm_unpacklo_epi8(d, zero),
			_mm_unpacklo_epi8(add, zero));
		const auto high = one(
			_mm_unpackhi_epi8(d, zero),
			_mm_unpackhi_epi8(add, zero));
		_mm_storeu_si128(
			reinterpret_cast<__m128i*>(to + i),
			_mm_xor_si128(_mm_packus_epi16(low, high), invert));
	}
#endif
	const auto flip = negative ? 0x00FFFFFFu : 0u;
	for (; i < count; ++i) {
		const auto d = (to[i] ^ flip) | (solid ? 0xFF000000u : 0u);
		const auto a = int(qAlpha(d));
		const auto mix = [&](int was, int add) {
			return std::min(
				was + (add * std::max(a - was, 0) + 127) / 255,
				255);
		};
		to[i] = qRgba(
			mix(qRed(d), qRed(light[i])),
			mix(qGreen(d), qGreen(light[i])),
			mix(qBlue(d), qBlue(light[i])),
			a) ^ flip;
	}
}

// Glass takes more light than the air around it.
[[nodiscard]] inline QRgb Brighter(QRgb c, int add) {
	const auto one = [&](int v) {
		return std::min(((v * 398) >> 8) + add, 255);
	};
	return qRgb(one(qRed(c)), one(qGreen(c)), one(qBlue(c)));
}

[[nodiscard]] inline QRgb Lighter(QRgb c, int add) {
	return qRgb(
		std::min(qRed(c) + add, 255),
		std::min(qGreen(c) + add, 255),
		std::min(qBlue(c) + add, 255));
}

[[nodiscard]] inline QRgb Mix(QRgb a, QRgb b, int part) {
	const auto one = [&](int x, int y) {
		return x + (((y - x) * part) >> 8);
	};
	return qRgb(
		one(qRed(a), qRed(b)),
		one(qGreen(a), qGreen(b)),
		one(qBlue(a), qBlue(b)));
}

// Every pixel of the small picture twice.
void Expand(const QRgb *line, int last, int x, QRgb *to, int count) {
	auto i = 0;
	for (; i < count && x < 0; ++i, ++x) {
		to[i] = line[0];
	}
	if (i < count && (x & 1) && (x >> 1) <= last) {
		to[i++] = line[x++ >> 1];
	}
#ifdef SAND_SSE
	for (; i + 8 <= count && (x >> 1) + 3 <= last; i += 8, x += 8) {
		const auto four = _mm_loadu_si128(
			reinterpret_cast<const __m128i*>(line + (x >> 1)));
		_mm_storeu_si128(
			reinterpret_cast<__m128i*>(to + i),
			_mm_unpacklo_epi32(four, four));
		_mm_storeu_si128(
			reinterpret_cast<__m128i*>(to + i + 4),
			_mm_unpackhi_epi32(four, four));
	}
#endif
	for (; i < count; ++i, ++x) {
		to[i] = line[std::min(x >> 1, last)];
	}
}

void Darken(QRgb *line, int count) {
	for (auto i = 0; i != count; ++i) {
		const auto c = line[i];
		line[i] = ((c >> 1) & 0x007F7F7Fu) + ((c >> 3) & 0x001F1F1Fu);
	}
}

struct Light {
	QImage air;
	QImage glass;
};

[[nodiscard]] Light MakeLight(const Wall &wall, QSize screen) {
	auto result = Light{ .air = Spread(wall, screen) };
	result.glass = QImage(result.air.size(), QImage::Format_RGB32);
	for (auto y = 0; y != result.air.height(); ++y) {
		const auto from = Row(result.air, y);
		const auto to = Row(result.glass, y);
		for (auto x = 0; x != result.air.width(); ++x) {
			to[x] = Brighter(from[x], 5);
		}
	}
	return result;
}

// ------------------------------------------------------------------ Layer

[[nodiscard]] QString &Mark() {
	static auto Value = QString();
	return Value;
}

[[nodiscard]] std::shared_ptr<const Wall> &Current() {
	static auto Value = std::shared_ptr<const Wall>();
	return Value;
}

[[nodiscard]] std::map<std::pair<int, int>, Light> &Spreads() {
	static auto Value = std::map<std::pair<int, int>, Light>();
	return Value;
}

[[nodiscard]] bool &LightTheme() {
	static auto Value = false;
	return Value;
}

class Layer;

[[nodiscard]] std::vector<Layer*> &Layers() {
	static auto Value = std::vector<Layer*>();
	return Value;
}

class Layer final : public QWidget {
public:
	Layer(QWidget *parent, bool main);
	~Layer();

	void drop(QPoint point);
	void setVisible(bool visible) override {
		// Some windows hide all children for their own animation.
		if (visible) {
			QWidget::setVisible(true);
		}
	}

protected:
	bool eventFilter(QObject *object, QEvent *e) override;
	void paintEvent(QPaintEvent *e) override;

private:
	struct Drop {
		QPointF center;
		qint64 started = 0;
		double size = 0.;
		int duration = 0;
		double bend = 0.;
	};

	void latch();
	void animate();
	[[nodiscard]] QRect area(const Drop &drop, qint64 now) const;
	void bend(QImage &image, const QRect &clip);
	void fill(QImage &image, const QRect &clip, const std::vector<Shape> &list);

	const bool _main = false;
	Light _light;
	QSize _screen;
	QPoint _shift; // Of the window on the screen, in pixels.
	QTimer _moved;
	QTimer _frames;
	QElapsedTimer _clock;
	std::vector<Drop> _drops;
	std::vector<Shape> _shapes;
	std::vector<Shape> _whole; // Before something has covered the window.
	std::vector<QRgb> _row;
	std::vector<QRgb> _half;
	std::vector<QRgb> _copy;
	qint64 _opened = -1;
	qint64 _last = 0;
	int _slow = 0;

};

Layer::Layer(QWidget *parent, bool main)
: QWidget(parent)
, _main(main) {
	setAttribute(Qt::WA_TransparentForMouseEvents);
	setAttribute(Qt::WA_NoSystemBackground);
	setFocusPolicy(Qt::NoFocus);
	setObjectName(QStringLiteral("sandLiquid"));
	setAccessibleName(QString());
	Layers().push_back(this);
	_clock.start();
	_moved.setSingleShot(true);
	_moved.setInterval(70);
	_moved.callOnTimeout(this, [this] {
		latch();
		update();
	});
	_frames.setTimerType(Qt::PreciseTimer);
	_frames.setInterval(16);
	_frames.callOnTimeout(this, [this] { animate(); });
	setGeometry(parent->rect());
	parent->installEventFilter(this);
	latch();
	show();
	raise();
	if (_main && !WeakState() && RippleState()) {
		_opened = 0;
		_drops.push_back({
			.center = QRectF(rect()).center(),
			.size = std::hypot(width(), height()) / 2. + 90.,
			.duration = kOpenMs,
			.bend = 16.,
		});
		_frames.start();
	}
}

bool Known(const QPaintDevice *device) {
	if (device->devType() != QInternal::Image) {
		return false;
	}
	const auto &all = Layers();
	return std::any_of(all.begin(), all.end(), [&](const Layer *layer) {
		const auto store = layer->window()->backingStore();
		return store && (store->paintDevice() == device);
	});
}

Layer::~Layer() {
	auto &all = Layers();
	all.erase(std::remove(all.begin(), all.end(), this), all.end());
}

bool Layer::eventFilter(QObject *object, QEvent *e) {
	if (object == parentWidget()) {
		switch (e->type()) {
		case QEvent::Resize:
			setGeometry(parentWidget()->rect());
			latch();
			update();
			break;
		case QEvent::Move:
			_moved.start();
			break;
		case QEvent::Show:
		case QEvent::ScreenChangeInternal:
			latch();
			raise();
			update();
			break;
		case QEvent::ChildAdded:
			// It always stays the last one, above everything.
			if (static_cast<QChildEvent*>(e)->child() != this
				&& static_cast<QChildEvent*>(e)->child()->isWidgetType()) {
				QTimer::singleShot(0, this, [this] { raise(); });
			}
			break;
		case QEvent::UpdateRequest: {
			// Right before the painting of the window.
			const auto list = parentWidget()->children();
			for (auto i = list.size(); i != 0; --i) {
				if (list[i - 1]->isWidgetType()) {
					if (list[i - 1] != this) {
						raise();
					}
					break;
				}
			}
		} break;
		default: break;
		}
	}
	return QWidget::eventFilter(object, e);
}

void Layer::latch() {
	const auto handle = window()->windowHandle();
	const auto screen = handle ? handle->screen() : window()->screen();
	if (!screen) {
		return;
	}
	const auto ratio = devicePixelRatioF();
	const auto place = screen->geometry();
	const auto size = (QSizeF(place.size()) * ratio).toSize();
	const auto corner = window()->mapToGlobal(QPoint()) - place.topLeft();
	_shift = QPoint(
		int(std::lround(corner.x() * ratio)),
		int(std::lround(corner.y() * ratio)));
	_screen = size;
	if (!Current()) {
		_light = Light();
		return;
	}
	auto &known = Spreads();
	const auto key = std::pair(size.width(), size.height());
	auto i = known.find(key);
	if (i == end(known)) {
		i = known.emplace(key, MakeLight(*Current(), size)).first;
	}
	_light = i->second;
}

void Layer::drop(QPoint point) {
	if (WeakState() || !RippleState() || !_main) {
		return;
	}
	if (_drops.size() > 2) {
		_drops.erase(_drops.begin());
	}
	_drops.push_back({
		.center = point,
		.started = _clock.elapsed(),
		.size = 74.,
		.duration = kDropMs,
		.bend = 9.,
	});
	if (!_frames.isActive()) {
		_last = 0;
		_frames.start();
	}
}

QRect Layer::area(const Drop &drop, qint64 now) const {
	const auto k = std::clamp((now - drop.started) / double(drop.duration), 0., 1.);
	const auto r = drop.size * (1. - (1. - k) * (1. - k)) + 30.;
	return QRectF(
		drop.center - QPointF(r, r),
		QSizeF(r, r) * 2.).toAlignedRect().intersected(rect());
}

void Layer::animate() {
	const auto now = _clock.elapsed();
	if (_last && now - _last > 42) {
		// The computer does not keep up: no more drops till the restart.
		if (++_slow > 8) {
			_drops.clear();
			_opened = -1;
			_frames.stop();
			RippleState() = false;
			update();
			return;
		}
	} else if (_slow) {
		--_slow;
	}
	_last = now;
	auto dirty = QRegion();
	for (const auto &drop : _drops) {
		dirty += area(drop, now);
	}
	if (_opened >= 0) {
		dirty = QRegion(rect());
		if (now > kOpenMs) {
			_opened = -1;
		}
	}
	_drops.erase(std::remove_if(_drops.begin(), _drops.end(), [&](
			const Drop &drop) {
		return now - drop.started >= drop.duration;
	}), _drops.end());
	if (_drops.empty() && _opened < 0) {
		_frames.stop();
	}
	update(dirty);
}

// Water on the glass: what is already painted is seen through a wave.
void Layer::bend(QImage &image, const QRect &clip) {
	const auto now = _clock.elapsed();
	const auto ratio = devicePixelRatioF();
	const auto stride = clip.width();
	for (const auto &drop : _drops) {
		const auto k = std::clamp(
			(now - drop.started) / double(drop.duration),
			0.,
			1.);
		const auto ring = drop.size * (1. - (1. - k) * (1. - k)) * ratio;
		const auto wide = 34. * ratio;
		const auto force = drop.bend * ratio * (1. - k) * std::min(k * 9., 1.);
		if (force < 0.3) {
			continue;
		}
		const auto at = QPointF(mapTo(window(), QPoint())) * ratio
			+ drop.center * ratio;
		const auto reach = int(std::ceil(ring + wide));
		const auto part = clip.intersected(QRect(
			QPoint(int(at.x()) - reach, int(at.y()) - reach),
			QPoint(int(at.x()) + reach, int(at.y()) + reach)));
		if (part.isEmpty()) {
			continue;
		}
		_copy.resize(size_t(stride) * clip.height());
		for (auto y = 0; y != clip.height(); ++y) {
			std::memcpy(
				_copy.data() + size_t(y) * stride,
				Row(image, clip.y() + y) + clip.x(),
				stride * 4);
		}
		const auto inner = std::max(ring - wide, 0.);
		for (auto y = part.top(); y <= part.bottom(); ++y) {
			const auto dy = y + 0.5 - at.y();
			const auto line = Row(image, y);
			const auto most = (ring + wide) * (ring + wide) - dy * dy;
			if (most <= 0.) {
				continue;
			}
			const auto span = std::sqrt(most);
			const auto least = inner * inner - dy * dy;
			const auto close = (least > 0.) ? std::sqrt(least) : 0.;
			const auto run = [&](double from, double till) {
				const auto first = std::max(int(at.x() + from), part.left());
				const auto last = std::min(int(at.x() + till), part.right());
				for (auto x = first; x <= last; ++x) {
					const auto dx = x + 0.5 - at.x();
					const auto length = std::sqrt(dx * dx + dy * dy) + 0.001;
					const auto u = (length - ring) / wide;
					if (u <= -1. || u >= 1.) {
						continue;
					}
					const auto hill = (1. - u * u);
					const auto move = force * hill * hill * u / length;
					const auto fx = std::clamp(
						x - clip.x() + dx * move,
						0.,
						clip.width() - 1.001);
					const auto fy = std::clamp(
						y - clip.y() + dy * move,
						0.,
						clip.height() - 1.001);
					const auto x0 = int(fx);
					const auto y0 = int(fy);
					const auto kx = int((fx - x0) * 256.);
					const auto ky = int((fy - y0) * 256.);
					const auto up = _copy.data() + size_t(y0) * stride + x0;
					const auto down = up + ((y0 + 1 < clip.height()) ? stride : 0);
					const auto next = (x0 + 1 < stride) ? 1 : 0;
					line[x] = Mix(
						Mix(up[0], up[next], kx),
						Mix(down[0], down[next], kx),
						ky);
				}
			};
			if (close > 0.) {
				run(-span, -close);
				run(close, span);
			} else {
				run(-span, span);
			}
		}
	}
}

void Layer::fill(
		QImage &image,
		const QRect &clip,
		const std::vector<Shape> &list) {
	const auto width = clip.width();
	const auto last = QPoint(_light.air.width() - 1, _light.air.height() - 1);
	const auto negative = LightTheme();
	const auto solid = !image.hasAlphaChannel();
	_row.resize(width);
	_half.resize(width);

	// Only the shapes that are there, the later ones are above.
	auto here = std::vector<std::pair<const Shape*, const Rim*>>();
	for (const auto &shape : list) {
		if (!shape.clip.intersects(clip)) {
			continue;
		} else if (shape.kind != Kind::Glass
			&& shape.part == 256
			&& !shape.key[2]
			&& shape.rect.intersected(shape.clip).contains(clip)) {
			here.clear();
		}
		here.push_back({ &shape, (shape.kind == Kind::Plain
				|| shape.kind == Kind::Clear)
			? nullptr
			: &RimFor(shape.key) });
	}

	const auto now = _clock.elapsed();
	const auto opening = (_opened >= 0);
	const auto ratio = devicePixelRatioF();
	const auto openedK = std::min(now / double(kOpenMs), 1.);
	const auto openedR = (std::hypot(this->width(), this->height()) / 2. + 90.)
		* (1. - (1. - openedK) * (1. - openedK)) * ratio;
	const auto middle = QPointF(image.width() / 2., image.height() / 2.);

	for (auto y = clip.top(); y <= clip.bottom(); ++y) {
		const auto ly = std::clamp((y + _shift.y()) >> 1, 0, last.y());
		const auto source = Row(_light.air, ly);
		const auto bright = Row(_light.glass, ly);
		Expand(
			source,
			last.x(),
			clip.left() + _shift.x(),
			_row.data(),
			width);
		for (const auto &[shape, rim] : here) {
			if (y < shape->clip.top() || y > shape->clip.bottom()) {
				continue;
			}
			const auto from = std::max(shape->clip.left(), clip.left());
			const auto till = std::min(shape->clip.right(), clip.right()) + 1;
			if (from >= till) {
				continue;
			}
			const auto out = _row.data() - clip.left();
			if (!rim) {
				Expand(
					source,
					last.x(),
					from + _shift.x(),
					(shape->part == 256) ? (out + from) : _half.data(),
					till - from);
				const auto dark = (shape->kind == Kind::Plain);
				if (shape->part == 256) {
					if (dark) {
						Darken(out + from, till - from);
					}
				} else {
					if (dark) {
						Darken(_half.data(), till - from);
					}
					for (auto x = from; x != till; ++x) {
						out[x] = Mix(out[x], _half[x - from], shape->part);
					}
				}
				continue;
			}
			const auto &line = rim->lines[y - shape->rect.top()];
			const auto left = shape->rect.left();
			const auto photo = (shape->kind == Kind::Photo);
			const auto ends = [&](int first, int count, int index) {
				const auto a = std::max(left + first, from);
				const auto b = std::min(left + first + count, till);
				for (auto x = a; x < b; ++x) {
					const auto &dot = rim->dots[index + x - left - first];
					if (!dot.part) {
						continue;
					}
					const auto part = (dot.part * shape->part + 128) >> 8;
					if (photo) {
						out[x] = Mix(out[x], 0xFF000000, part + 1);
						continue;
					}
					const auto light = Row(
						_light.glass,
						std::clamp(ly + dot.y, 0, last.y())
					)[std::clamp(
						((x + _shift.x()) >> 1) + dot.x,
						0,
						last.x())];
					const auto color = dot.light
						? Lighter(light, dot.light)
						: light;
					out[x] = (part >= 255)
						? color
						: Mix(out[x], color, part + 1);
				}
			};
			ends(0, line.left, line.first);
			ends(line.right, line.till - line.right, line.second);
			const auto a = std::max(left + line.left, from);
			const auto b = std::min(left + line.right, till);
			if (photo) {
				for (auto x = a; x < b; ++x) {
					out[x] = Mix(out[x], 0xFF000000, shape->part);
				}
			} else if (a < b) {
				Expand(
					bright,
					last.x(),
					a + _shift.x(),
					(shape->part == 256) ? (out + a) : _half.data(),
					b - a);
				if (shape->part != 256) {
					for (auto x = a; x < b; ++x) {
						out[x] = Mix(out[x], _half[x - a], shape->part);
					}
				}
			}
		}
		if (opening) {
			// Black outside of the wave, a soft border of it.
			const auto dy = y - middle.y();
			const auto soft = 70. * ratio;
			const auto half = [&](double radius) {
				const auto most = radius * radius - dy * dy;
				return (radius > 0. && most > 0.) ? std::sqrt(most) : 0.;
			};
			const auto outer = half(openedR);
			const auto inner = half(openedR - soft);
			for (auto i = 0; i != width; ++i) {
				const auto dx = std::abs(clip.left() + i - middle.x());
				if (dx >= outer) {
					_row[i] = 0xFF000000;
				} else if (dx >= inner) {
					const auto d = std::sqrt(dx * dx + dy * dy);
					_row[i] = Mix(0xFF000000, _row[i], int(std::clamp(
						(openedR - d) / soft,
						0.,
						1.) * 256.));
				}
			}
		}
		Blend(Row(image, y) + clip.left(), _row.data(), width, negative, solid);
	}
}

void Layer::paintEvent(QPaintEvent *e) {
	if (_light.air.isNull()) {
		latch();
	}
	auto p = QPainter(this);
	const auto engine = p.paintEngine();
	const auto image = Target(this);
	if (!image || !engine || engine->paintDevice() != image) {
		// Someone takes a picture of the window, it will be painted below
		// this layer again.
		return;
	}
	// Exactly the pixels that were painted below, also for 125% and 150%.
	auto clip = engine->systemClip();
	if (clip.isEmpty()) {
		clip = QRegion(image->rect());
	}
	clip &= image->rect();

	const auto ratio = devicePixelRatioF();
	const auto box = clip.boundingRect();
	_shapes.clear();
	Gather(window(), QPoint(), QRectF(
		box.x() / ratio,
		box.y() / ratio,
		box.width() / ratio,
		box.height() / ratio
	).toAlignedRect().intersected(window()->rect()), ratio, _shapes);
	auto covered = false;
	for (auto i = 0; i != int(_shapes.size()); ++i) {
		covered = covered || (_shapes[i].kind == Kind::Plain);
		if (_shapes[i].kind == Kind::Again) {
			// A ready picture of the window is there instead of it.
			_shapes.erase(_shapes.begin(), _shapes.begin() + i + 1);
			_shapes.insert(_shapes.begin(), _whole.begin(), _whole.end());
			i = int(_whole.size()) - 1;
			covered = true;
		}
	}
	if (!covered
		&& box.width() * 2 > image->width()
		&& box.height() * 4 > image->height() * 3) {
		_whole = _shapes;
	}
	if (!_light.air.isNull()) {
		if (!_drops.empty()) {
			bend(*image, (clip.rectCount() == 1) ? box : QRect());
		}
		for (const auto &rect : clip) {
			fill(*image, rect, _shapes);
		}
	}
}

// ------------------------------------------------------------------ Start

void Refresh(bool force) {
	static auto Busy = false;
	const auto path = WallPath();
	const auto mark = WallMark(path) + (LightTheme() ? '1' : '0');
	if (Busy || (!force && mark == Mark())) {
		return;
	}
	Busy = true;
	const auto color = WallColor();
	const auto light = LightTheme();
	const auto done = [=](std::shared_ptr<const Wall> wall) {
		Busy = false;
		Mark() = mark;
		Current() = std::move(wall);
		Spreads().clear();
		for (const auto layer : Layers()) {
			auto event = QEvent(QEvent::ScreenChangeInternal);
			static_cast<QObject*>(layer)->eventFilter(
				layer->parentWidget(),
				&event);
		}
	};
	if (!Current()) {
		// The first one is ready before the first window.
		done(std::make_shared<Wall>(ReadWall(path, color, light)));
		return;
	}
	QThreadPool::globalInstance()->start([=] {
		auto wall = std::make_shared<const Wall>(ReadWall(path, color, light));
		QMetaObject::invokeMethod(qApp, [=] {
			done(wall);
		}, Qt::QueuedConnection);
	});
}

class Watcher final : public QObject {
public:
	using QObject::QObject;

protected:
	bool eventFilter(QObject *object, QEvent *e) override {
		const auto type = e->type();
		if (type == QEvent::Paint) {
			if (object->isWidgetType()) {
				Painted(
					static_cast<QWidget*>(object),
					static_cast<QPaintEvent*>(e)->region());
			}
		} else if (type == QEvent::Resize) {
			// Its old shapes are not right any more, it is painted again.
			const auto i = object->isWidgetType()
				? Owners().find(static_cast<QWidget*>(object))
				: Owners().end();
			if (i != Owners().end()) {
				i->second.pieces.clear();
			}
		} else if (type == QEvent::Show) {
			if (object->isWidgetType()) {
				const auto widget = static_cast<QWidget*>(object);
				if (widget->isWindow()) {
					attach(widget);
				}
			}
		} else if (type == QEvent::WindowActivate) {
			if (object->isWidgetType()
				&& static_cast<QWidget*>(object)->isWindow()) {
				Refresh(false);
				std::erase_if(Owners(), [](const auto &pair) {
					return !pair.second.widget;
				});
			}
		} else if (type == QEvent::MouseButtonPress
			&& object->isWidgetType()) {
			const auto event = static_cast<QMouseEvent*>(e);
			const auto widget = static_cast<QWidget*>(object);
			if (event->button() == Qt::LeftButton
				&& event->timestamp() != _pressed) {
				_pressed = event->timestamp();
				for (const auto layer : Layers()) {
					if (layer->window() == widget->window()) {
						layer->drop(layer->mapFromGlobal(
							event->globalPosition().toPoint()));
						break;
					}
				}
			}
		}
		return QObject::eventFilter(object, e);
	}

private:
	void attach(QWidget *widget) {
		for (const auto layer : Layers()) {
			if (layer->parentWidget() == widget) {
				return;
			}
		}
		// The viewer of photos, calls and small hints stay as they are.
		const auto name = QByteArray(widget->metaObject()->className());
		const auto kind = widget->windowType();
		if (kind == Qt::ToolTip
			|| kind == Qt::SplashScreen
			|| widget->testAttribute(Qt::WA_PaintOnScreen)
			|| name.contains("OpenGL")
			|| name.contains("Rhi")
			|| widget->property("sandNoLiquid").toBool()
			|| widget->width() < 60
			|| widget->height() < 30) {
			return;
		}
		new Layer(widget, kind == Qt::Window && widget->width() > 300);
	}

	quint64 _pressed = 0;

};

} // namespace

bool On() {
	static const auto Value = Wanted();
	return Value;
}

bool Wanted() {
	return Stored().value(QStringLiteral("liquid"), false).toBool();
}

void SetWanted(bool enabled) {
	auto settings = Stored();
	settings.setValue(QStringLiteral("liquid"), enabled);
	settings.sync();
}

bool Ripples() {
	return RippleState();
}

void SetRipples(bool enabled) {
	RippleState() = enabled;
	Stored().setValue(QStringLiteral("liquidRipples"), enabled);
}

void SetWeak(bool weak) {
	WeakState() = weak;
	if (On()) {
		for (const auto layer : Layers()) {
			layer->update();
		}
	}
}

void Start(bool weak) {
	WeakState() = weak;
	static auto Started = false;
	if (Started || !On()) {
		return;
	}
	Started = true;
	Refresh(true);
	qApp->installEventFilter(new Watcher(qApp));
}

void Glass(QPainter &p, const QRectF &rect, double radius) {
	if (On()) {
		Add(p, Kind::Glass, rect, { radius, radius, radius, radius });
	}
}

void Glass(QPainter &p, const QRectF &rect, const Corners &corners) {
	if (On()) {
		Add(p, Kind::Glass, rect, corners);
	}
}

void Photo(QPainter &p, const QRectF &rect, double radius) {
	if (On()) {
		Add(p, Kind::Photo, rect, { radius, radius, radius, radius });
	}
}

void Photo(QPainter &p, const QRectF &rect, const Corners &corners) {
	if (On()) {
		Add(p, Kind::Photo, rect, corners);
	}
}

void Clear(QPainter &p, const QRectF &rect) {
	if (On()) {
		Add(p, Kind::Clear, rect, {});
	}
}

void Again(QPainter &p, const QRectF &rect) {
	if (On()) {
		Add(p, Kind::Again, rect, {});
	}
}

void Keep(QWidget *widget, double radius) {
	if (On()) {
		auto &owner = Owners()[widget];
		owner = Owner{ .widget = widget, .whole = radius };
	}
}

Pause::Pause() {
	++Paused();
}

Pause::~Pause() {
	--Paused();
}

void SetLight(bool light) {
	if (On() && LightTheme() != light) {
		LightTheme() = light;
		QTimer::singleShot(0, qApp, [] { Refresh(true); });
	}
}

void Cover(QPainter &p, const QRectF &rect) {
	if (On()) {
		Add(p, Kind::Plain, rect, {});
	}
}

} // namespace Liquid
