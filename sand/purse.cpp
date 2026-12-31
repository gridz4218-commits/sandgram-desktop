/*
Sandgram: the sand of the wallet window. By woyd (@alacud).
License: GPL-3.0-or-later with OpenSSL exception, same as Telegram Desktop.
*/
#include "ui/effects/sand_purse.h"

#include "ui/abstract_button.h"
#include "ui/effects/sand.h"

#include <QtCore/QElapsedTimer>
#include <QtCore/QPointer>
#include <QtCore/QRandomGenerator>
#include <QtCore/QTimer>
#include <QtGui/QFontMetrics>
#include <QtGui/QMouseEvent>
#include <QtGui/QPainter>
#include <QtGui/QPainterPath>
#include <QtWidgets/QWidget>

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace SandCard {
namespace {

constexpr auto kPi = 3.14159265358979;
constexpr auto kFrame = 16;

[[nodiscard]] double Clamp(double value) {
	return std::clamp(value, 0., 1.);
}

[[nodiscard]] double Smooth(double value) {
	value = Clamp(value);
	return value * value * (3. - 2. * value);
}

[[nodiscard]] double Curve(double a, double b, double c, double d, double t) {
	const auto m = 1. - t;
	return m * m * m * a
		+ 3. * m * m * t * b
		+ 3. * m * t * t * c
		+ t * t * t * d;
}

// Grains are written right into the pixels, it is many times faster.
class Canvas final {
public:
	void begin(QSize size, double ratio) {
		const auto real = QSize(
			std::max(int(std::ceil(size.width() * ratio)), 1),
			std::max(int(std::ceil(size.height() * ratio)), 1));
		if (_image.size() != real) {
			_image = QImage(real, QImage::Format_ARGB32_Premultiplied);
		}
		_image.setDevicePixelRatio(1.);
		_image.fill(Qt::transparent);
		_ratio = ratio;
		_line = _image.bytesPerLine() / int(sizeof(QRgb));
		_bits = reinterpret_cast<QRgb*>(_image.bits());
	}
	void dot(double x, double y, QRgb color, double opacity, double size) {
		const auto left = int(std::floor(x * _ratio));
		const auto top = int(std::floor(y * _ratio));
		const auto side = std::max(int(std::lround(size * _ratio)), 1);
		const auto value = int(Clamp(opacity) * 255);
		if (value < 5
			|| left < 0
			|| top < 0
			|| left + side > _image.width()
			|| top + side > _image.height()) {
			return;
		}
		const auto pixel = qRgba(
			qRed(color) * value / 255,
			qGreen(color) * value / 255,
			qBlue(color) * value / 255,
			value);
		for (auto row = top; row != top + side; ++row) {
			for (auto column = left; column != left + side; ++column) {
				auto &now = _bits[row * _line + column];
				if (qAlpha(now) < value) {
					now = pixel;
				}
			}
		}
	}
	void paint(QPainter &p) const {
		p.drawImage(QRectF(
			0.,
			0.,
			_image.width() / _ratio,
			_image.height() / _ratio), _image);
	}

private:
	QImage _image;
	QRgb *_bits = nullptr;
	int _line = 0;
	double _ratio = 1.;

};

struct Facet {
	double x = 0.;
	double y = 0.;
	double z = 0.;
	int side = 0; // 9 is an edge.
	double turn = 0.;
	double reach = 0.;
	double lucky = 0.;
};

[[nodiscard]] const std::vector<Facet> &Facets() {
	static const auto Result = [] {
		using Point = std::array<double, 3>;
		auto random = QRandomGenerator(5);
		const auto next = [&] { return random.generateDouble(); };
		const auto ring = [](double radius, double y, double shift) {
			auto result = std::array<Point, 8>();
			for (auto i = 0; i != 8; ++i) {
				const auto angle = (i + shift) * kPi / 4.;
				result[i] = {
					std::cos(angle) * radius,
					y,
					std::sin(angle) * radius,
				};
			}
			return result;
		};
		const auto top = ring(.56, -.5, 0.);
		const auto middle = ring(.86, -.28, .5);
		const auto wide = ring(1., -.08, 0.);
		const auto low = Point{ 0., .86, 0. };
		const auto roof = Point{ 0., -.5, 0. };
		struct Face {
			Point a;
			Point b;
			Point c;
			int side = 0;
		};
		auto edges = std::vector<std::pair<Point, Point>>();
		auto faces = std::vector<Face>();
		for (auto i = 0; i != 8; ++i) {
			const auto n = (i + 1) % 8;
			edges.push_back({ top[i], top[n] });
			edges.push_back({ wide[i], wide[n] });
			edges.push_back({ top[i], middle[i] });
			edges.push_back({ top[n], middle[i] });
			edges.push_back({ middle[i], wide[i] });
			edges.push_back({ middle[i], wide[n] });
			edges.push_back({ wide[i], low });
			faces.push_back({ top[i], top[n], middle[i], 0 });
			faces.push_back({ top[i], middle[i], wide[i], 1 });
			faces.push_back({ middle[i], wide[i], wide[n], 2 });
			faces.push_back({ wide[i], wide[n], low, 3 });
			faces.push_back({ top[i], top[n], roof, 4 });
		}
		auto result = std::vector<Facet>();
		const auto put = [&](Point point, int side) {
			result.push_back({
				.x = point[0],
				.y = point[1],
				.z = point[2],
				.side = side,
				.turn = next() * 2. * kPi,
				.reach = next(),
				.lucky = next(),
			});
		};
		for (auto i = 0; i != 1700; ++i) {
			const auto &edge = edges[i % edges.size()];
			const auto part = next();
			auto point = Point();
			for (auto j = 0; j != 3; ++j) {
				point[j] = edge.first[j]
					+ (edge.second[j] - edge.first[j]) * part
					+ (next() - .5) * .022;
			}
			put(point, 9);
		}
		for (auto i = 0; i != 1500; ++i) {
			const auto &face = faces[i % faces.size()];
			auto a = next();
			auto b = next();
			if (a + b > 1.) {
				a = 1. - a;
				b = 1. - b;
			}
			auto point = Point();
			for (auto j = 0; j != 3; ++j) {
				point[j] = face.a[j]
					+ (face.b[j] - face.a[j]) * a
					+ (face.c[j] - face.a[j]) * b;
			}
			put(point, face.side);
		}
		for (auto i = int(result.size()) - 1; i > 0; --i) {
			std::swap(result[i], result[int(next() * (i + 1))]);
		}
		return result;
	}();
	return Result;
}

class Diamond final : public QWidget {
public:
	Diamond(
		QWidget *parent,
		double hole,
		bool calm,
		std::function<void()> past)
	: QWidget(parent)
	, _hole(hole)
	, _calm(calm)
	, _past(std::move(past)) {
		setMouseTracking(true);
		setCursor(Qt::PointingHandCursor);
		_clock.start();
		connect(&_timer, &QTimer::timeout, this, [=] { step(); });
	}

protected:
	void showEvent(QShowEvent *e) override {
		if (!_calm) {
			_timer.start(kFrame);
		}
	}
	void hideEvent(QHideEvent *e) override {
		_timer.stop();
	}
	void paintEvent(QPaintEvent *e) override {
		const auto time = _calm ? 9000. : double(_clock.elapsed());
		const auto side = double(width());
		const auto shrink = Smooth((time - 520.) / 620.);
		const auto tiny = _hole * .84;
		const auto scale = side * .336 * (1. - shrink)
			+ tiny * shrink
			+ _near * (side * .23 - tiny) * shrink;
		const auto center = QPointF(
			side / 2.,
			height() / 2. - side * .1 * (1. - shrink));

		auto p = QPainter(this);
		p.setRenderHint(QPainter::Antialiasing);
		p.setPen(Qt::NoPen);
		const auto cover = 1. - Smooth((time - 430.) / 520.);
		if (cover > 0.) {
			p.setOpacity(cover);
			p.fillRect(rect(), Qt::white);
			p.setOpacity(1.);
		}
		p.setBrush(Qt::white);
		p.drawEllipse(center, scale * 1.08, scale * 1.);

		_canvas.begin(size(), devicePixelRatioF());
		const auto cosA = std::cos(_angle);
		const auto sinA = std::sin(_angle);
		const auto tilt = .34 + _tilt + .08 * std::sin(time * .0011);
		const auto cosT = std::cos(tilt);
		const auto sinT = std::sin(tilt);
		const auto gather = Smooth(time / 520.);
		const auto blown = (_blown >= 0.) ? (time - _blown) / 1150. : 1.;
		const auto burst = (blown > 0. && blown < 1.)
			? std::sin(kPi * std::pow(blown, .6))
			: 0.;
		const auto &all = Facets();
		const auto count = int(all.size() * std::min(.2 + scale / 60., 1.));
		static constexpr auto kColors = std::array<QRgb, 5>{
			0xff101012U,
			0xff2f7f9eU,
			0xff9c4f86U,
			0xff94752cU,
			0xff5d4fa8U,
		};
		for (auto i = 0; i != count; ++i) {
			const auto &grain = all[i];
			const auto x3 = grain.x * cosA + grain.z * sinA;
			const auto z3 = -grain.x * sinA + grain.z * cosA;
			const auto y3 = grain.y * cosT - z3 * sinT;
			const auto depth = grain.y * sinT + z3 * cosT;
			const auto wide = 1. + depth * .16;
			auto x = center.x() + x3 * scale * wide;
			auto y = center.y() + (y3 + .02) * scale * wide;
			auto opacity = ((grain.side == 9) ? .95 : .5)
				* ((depth > 0.) ? 1. : .26);
			if (gather < 1.) {
				const auto away = (1. - gather) * side * (.14 + grain.reach * .37);
				x += std::cos(grain.turn) * away;
				y += std::sin(grain.turn) * away;
				opacity *= gather;
			}
			if (burst > 0.) {
				const auto away = burst * side * (.05 + grain.reach * .27);
				const auto turn = grain.turn + blown * 1.8;
				x += std::cos(turn) * away;
				y += std::sin(turn) * away;
				opacity *= 1. - burst * .35;
			}
			const auto tone = (grain.lucky < .62)
				? 0
				: (int((std::atan2(x3, z3) + kPi) * 1.273
					+ grain.side * .8
					+ std::abs(_angle) * .6) % 5);
			_canvas.dot(x, y, kColors[tone], opacity, 1.);
		}
		_canvas.paint(p);
		_radius = scale;
	}
	void mousePressEvent(QMouseEvent *e) override {
		if (e->button() != Qt::LeftButton) {
			return;
		} else if (inside(e->pos())) {
			_drag = true;
			_moved = 0.;
			_speed = 0.;
			_last = e->pos();
			_lastAt = _clock.elapsed();
			setCursor(Qt::ClosedHandCursor);
		} else {
			_pressed = true;
		}
	}
	void mouseMoveEvent(QMouseEvent *e) override {
		if (!_drag) {
			_over = inside(e->pos());
			setCursor(_over ? Qt::OpenHandCursor : Qt::PointingHandCursor);
			return;
		}
		const auto by = e->pos() - _last;
		const auto now = _clock.elapsed();
		const auto passed = std::max(int(now - _lastAt), 8) / 1000.;
		_angle += by.x() * .014;
		_tilt = std::clamp(_tilt + by.y() * .01, -1.1, 1.1);
		_speed = _speed * .6
			+ std::clamp(by.x() * .014 / passed, -14., 14.) * .4;
		_moved += std::abs(by.x()) + std::abs(by.y());
		_last = e->pos();
		_lastAt = now;
	}
	void mouseReleaseEvent(QMouseEvent *e) override {
		if (e->button() != Qt::LeftButton) {
			return;
		} else if (_drag) {
			_drag = false;
			if (_clock.elapsed() - _lastAt > 90) {
				_speed = 0.;
			}
			if (_moved < 6. && !_calm) {
				_blown = double(_clock.elapsed());
			}
			_over = inside(e->pos());
			setCursor(_over ? Qt::OpenHandCursor : Qt::PointingHandCursor);
		} else if (_pressed) {
			_pressed = false;
			if (rect().contains(e->pos()) && _past) {
				const auto past = _past;
				past();
			}
		}
	}
	void leaveEvent(QEvent *e) override {
		_over = false;
	}

private:
	[[nodiscard]] bool inside(QPoint point) const {
		const auto by = QPointF(point) - QPointF(width() / 2., height() / 2.);
		return !_calm
			&& (_clock.elapsed() > 1000)
			&& (std::hypot(by.x(), by.y()) < std::max(_radius, _hole));
	}
	void step() {
		const auto now = _clock.elapsed();
		const auto passed = std::min((now - _stepped) / 1000., .05);
		_stepped = now;
		const auto target = (_over || _drag) ? 1. : 0.;
		_near += (target - _near) * std::min(passed * 7., 1.);
		if (!_drag) {
			const auto shrink = Smooth((now - 520.) / 620.);
			_angle += passed * (.7 + 3.2 * (1. - shrink) + _speed);
			_speed *= std::exp(-passed * 1.5);
			_tilt *= std::exp(-passed * 2.2);
		}
		update();
	}

	const double _hole = 0.;
	const bool _calm = false;
	const std::function<void()> _past;
	QTimer _timer;
	QElapsedTimer _clock;
	Canvas _canvas;
	qint64 _stepped = 0;
	qint64 _lastAt = 0;
	QPoint _last;
	double _angle = -2.5;
	double _tilt = 0.;
	double _speed = 0.;
	double _near = 0.;
	double _radius = 0.;
	double _moved = 0.;
	double _blown = -1.;
	bool _over = false;
	bool _drag = false;
	bool _pressed = false;

};

class Digits final : public QWidget {
public:
	Digits(
		QWidget *parent,
		const QRect &card,
		double radius,
		const QString &text,
		QFont font,
		const QColor &back,
		const QColor &color,
		bool out)
	: QWidget(parent)
	, _card(card)
	, _radius(radius)
	, _back(back)
	, _color(color.rgb())
	, _out(out) {
		setAttribute(Qt::WA_TransparentForMouseEvents);
		setGeometry(parent->rect());
		prepare(text, std::move(font));
		_clock.start();
		connect(&_timer, &QTimer::timeout, this, [=] {
			if (_clock.elapsed() >= (_out ? 2620 : 2480)) {
				_timer.stop();
				hide();
				deleteLater();
				return;
			}
			update();
		});
		_timer.start(kFrame);
	}

protected:
	void paintEvent(QPaintEvent *e) override {
		const auto time = double(_clock.elapsed());
		const auto till = _out ? 2130. : 1990.;
		const auto shown = 1.
			* Smooth(time / 320.)
			* (1. - Smooth((time - till) / 480.));
		auto p = QPainter(this);
		p.setRenderHint(QPainter::Antialiasing);
		if (shown > 0.) {
			auto path = QPainterPath();
			path.addRect(rect());
			path.addRoundedRect(_card, _radius, _radius);
			p.setOpacity(shown);
			p.fillPath(path, _back);
			p.setOpacity(1.);
		}
		_canvas.begin(size(), devicePixelRatioF());
		const auto glare = ((time - 820.) / 620.) * 1.5 - .25;
		static constexpr auto kColors = std::array<QRgb, 4>{
			0xff9fe6ffU,
			0xffffb8ecU,
			0xffffe3a0U,
			0xffb9a6ffU,
		};
		for (const auto &grain : _grains) {
			auto x = 0.;
			auto y = 0.;
			auto opacity = 1.;
			if (!(_out ? leave(grain, time, x, y, opacity)
				: come(grain, time, x, y, opacity))) {
				continue;
			}
			const auto light = std::max(
				1. - std::abs(grain.part - glare) * 7.,
				0.);
			_canvas.dot(
				x,
				y,
				((grain.tone < .7)
					? _color
					: kColors[int(grain.part * 3 + grain.tone * 9) % 4]),
				opacity * (.72 + .28 * light),
				grain.size + light * .6);
		}
		_canvas.paint(p);
	}

private:
	struct Grain {
		double x = 0.;
		double y = 0.;
		double cardX = 0.;
		double cardY = 0.;
		double part = 0.;
		double turn = 0.;
		double lucky = 0.;
		double tone = 0.;
		double size = 1.;
	};

	void prepare(const QString &text, QFont font) {
		const auto wide = double(width());
		const auto high = double(height());
		_centerX = _card.x() + _card.width() / 2.;
		_centerY = std::min(high - 60., _card.y() + _card.height() + 105.);
		auto pixels = 78;
		font.setBold(true);
		font.setPixelSize(pixels);
		const auto width = QFontMetrics(font).horizontalAdvance(text);
		if (width > wide * .84) {
			pixels = std::max(int(pixels * wide * .84 / width), 12);
			font.setPixelSize(pixels);
		}
		const auto metrics = QFontMetrics(font);
		auto image = QImage(
			metrics.horizontalAdvance(text) + pixels / 2,
			metrics.height() + 4,
			QImage::Format_ARGB32_Premultiplied);
		image.fill(Qt::transparent);
		{
			auto p = QPainter(&image);
			p.setRenderHint(QPainter::TextAntialiasing);
			p.setFont(font);
			p.setPen(Qt::white);
			p.drawText(image.rect(), Qt::AlignCenter, text);
		}
		auto places = std::vector<QPoint>();
		for (auto y = 0; y != image.height(); ++y) {
			const auto line = reinterpret_cast<const QRgb*>(
				image.constScanLine(y));
			for (auto x = 0; x != image.width(); ++x) {
				if (qAlpha(line[x]) > 140) {
					places.push_back({ x, y });
				}
			}
		}
		if (places.empty()) {
			return;
		}
		auto random = QRandomGenerator(3);
		const auto next = [&] { return random.generateDouble(); };
		_grains.reserve(4600);
		for (auto i = 0; i != 4600; ++i) {
			const auto place = places[int(next() * places.size())];
			_grains.push_back({
				.x = _centerX + place.x() - image.width() / 2. + next() - .5,
				.y = _centerY + place.y() - image.height() / 2. + next() - .5,
				.cardX = _card.x() + 14. + next() * (_card.width() - 28.),
				.cardY = _card.y() + 12. + next() * (_card.height() - 24.),
				.part = place.x() / double(image.width()),
				.turn = next() * 2. * kPi,
				.lucky = next(),
				.tone = next(),
				.size = (next() < .2) ? 1.6 : 1.1,
			});
		}
	}
	[[nodiscard]] bool leave(
			const Grain &grain,
			double time,
			double &x,
			double &y,
			double &opacity) const {
		const auto come = Smooth(
			(time - grain.lucky * 300. - grain.part * 120.) / 640.);
		if (come <= 0.) {
			return false;
		}
		const auto wave = std::sin(come * kPi);
		x = grain.cardX + (grain.x - grain.cardX) * come
			+ std::cos(grain.turn + come * 4.) * wave * 30.;
		y = grain.cardY + (grain.y - grain.cardY) * come
			+ std::sin(grain.turn + come * 4.) * wave * 20.;
		opacity = std::min(come * 3., 1.);
		const auto away = Clamp(
			(time - 1690. + grain.part * 190. - grain.lucky * 130.) / 760.);
		if (away >= 1.) {
			return false;
		} else if (away > 0.) {
			const auto part = away * away * (1.6 - .6 * away);
			const auto tight = 1.16 - away;
			const auto wide = double(width());
			const auto spread = away * 16. * grain.tone;
			x = Curve(
				grain.x,
				grain.x * tight + (_centerX - 90.) * (1. - tight),
				_centerX + wide * .12,
				_centerX + wide * .3,
				part) + std::cos(grain.turn) * spread;
			y = Curve(
				grain.y,
				_centerY + 46.,
				_centerY - 90.,
				-40. - grain.tone * 60.,
				part) + std::sin(grain.turn) * spread;
			opacity *= 1. - away * away * .35;
		}
		return true;
	}
	[[nodiscard]] bool come(
			const Grain &grain,
			double time,
			double &x,
			double &y,
			double &opacity) const {
		const auto fly = Clamp(
			(time - grain.part * 190. - grain.lucky * 150.) / 820.);
		if (fly <= 0.) {
			return false;
		}
		const auto part = 1. - std::pow(1. - fly, 2.4);
		const auto tight = part * part;
		const auto wide = double(width());
		const auto cosine = std::cos(grain.turn) * grain.tone;
		const auto sine = std::sin(grain.turn) * grain.tone;
		x = Curve(
			_centerX - wide * .3 + cosine * 14.,
			_centerX - wide * .12 + cosine * 16.,
			(_centerX - 90.) * (1. - tight) + grain.x * tight,
			grain.x,
			part);
		y = Curve(
			-40. - grain.tone * 60. + sine * 14.,
			_centerY - 90. + sine * 16.,
			_centerY + 46.,
			grain.y,
			part);
		opacity = std::min(fly * 6., 1.);
		const auto fall = Smooth((time - 1560. - grain.lucky * 260.) / 560.);
		if (fall >= 1.) {
			return false;
		} else if (fall > 0.) {
			const auto wave = std::sin(fall * kPi);
			x = grain.x + (grain.cardX - grain.x) * fall
				+ std::cos(grain.turn + fall * 4.) * wave * 30.;
			y = grain.y + (grain.cardY - grain.y) * fall
				+ std::sin(grain.turn + fall * 4.) * wave * 20.;
			opacity *= std::min((1. - fall) * 5., 1.);
		}
		return true;
	}

	const QRect _card;
	const double _radius = 0.;
	const QColor _back;
	const QRgb _color = 0;
	const bool _out = false;
	std::vector<Grain> _grains;
	double _centerX = 0.;
	double _centerY = 0.;
	QTimer _timer;
	QElapsedTimer _clock;
	Canvas _canvas;

};

class Action final : public Ui::AbstractButton {
public:
	Action(QWidget *parent, const QString &text, const QFont &font, bool up)
	: AbstractButton(parent)
	, _text(text)
	, _font(font)
	, _up(up) {
		setAccessibleName(text);
	}

protected:
	void paintEvent(QPaintEvent *e) override {
		const auto metrics = QFontMetrics(_font);
		const auto side = std::max(height() - metrics.height() - 5, 10);
		const auto shrink = isDown() ? side * .03 : 0.;
		const auto circle = QRectF(
			(width() - side) / 2.,
			0.,
			side,
			side).adjusted(shrink, shrink, -shrink, -shrink);
		auto p = QPainter(this);
		p.setRenderHint(QPainter::Antialiasing);
		if (isDisabled()) {
			p.setOpacity(.4);
		}
		p.setPen(Qt::NoPen);
		p.setBrush(_up ? Ui::Sand::Fg() : Ui::Sand::Panel());
		if (isOver() && !isDisabled()) {
			p.setOpacity(.86);
		}
		p.drawEllipse(circle);
		p.setOpacity(isDisabled() ? .4 : 1.);
		const auto unit = side / 52.;
		p.setPen(QPen(
			_up ? Ui::Sand::Bg() : Ui::Sand::Fg(),
			2.4 * unit,
			Qt::SolidLine,
			Qt::RoundCap,
			Qt::RoundJoin));
		p.setBrush(Qt::NoBrush);
		p.save();
		p.translate(circle.center());
		if (!_up) {
			p.rotate(180.);
		}
		p.drawLine(QPointF(0., 8.5 * unit), QPointF(0., -8.5 * unit));
		p.drawPolyline(QPolygonF({
			QPointF(-7. * unit, -1.5 * unit),
			QPointF(0., -8.5 * unit),
			QPointF(7. * unit, -1.5 * unit),
		}));
		p.restore();
		p.setFont(_font);
		p.setPen(Ui::Sand::Fg());
		p.drawText(
			QRect(0, height() - metrics.height(), width(), metrics.height()),
			Qt::AlignCenter,
			metrics.elidedText(_text, Qt::ElideRight, width()));
	}
	void onStateChanged(State was, StateChangeSource source) override {
		update();
	}

private:
	const QString _text;
	const QFont _font;
	const bool _up = false;

};

class Key final : public QWidget {
public:
	Key(QWidget *parent, bool calm) : QWidget(parent), _calm(calm) {
		setAttribute(Qt::WA_TransparentForMouseEvents);
		_clock.start();
		connect(&_timer, &QTimer::timeout, this, [=] {
			if (_clock.elapsed() > 1500) {
				_timer.stop();
			}
			update();
		});
	}

protected:
	void showEvent(QShowEvent *e) override {
		if (!_calm && _clock.elapsed() <= 1500) {
			_timer.start(kFrame);
		}
	}
	void hideEvent(QHideEvent *e) override {
		_timer.stop();
	}
	void paintEvent(QPaintEvent *e) override {
		prepare();
		const auto time = _calm ? 9000. : double(_clock.elapsed());
		const auto scale = height() / 100.;
		const auto left = (width() - height()) / 2.;
		const auto color = Ui::Sand::Fg().rgb();
		_canvas.begin(size(), devicePixelRatioF());
		for (const auto &grain : _grains) {
			const auto come = Smooth((time - grain.start) / 760.);
			if (come <= 0.) {
				continue;
			}
			const auto away = (1. - come) * (30. + grain.reach * 60.);
			const auto turn = grain.turn + (1. - come) * 3.;
			_canvas.dot(
				left + (grain.x + std::cos(turn) * away) * scale,
				(grain.y + std::sin(turn) * away) * scale,
				color,
				come * grain.opacity,
				grain.size);
		}
		auto p = QPainter(this);
		_canvas.paint(p);
	}

private:
	struct Grain {
		double x = 0.;
		double y = 0.;
		double start = 0.;
		double reach = 0.;
		double turn = 0.;
		double opacity = 0.;
		double size = 1.;
	};

	void prepare() {
		if (!_grains.empty()) {
			return;
		}
		auto path = QPainterPath();
		path.addEllipse(QPointF(64., 34.), 26., 26.);
		path.addEllipse(QPointF(71., 27.), 8., 8.);
		auto stem = QPainterPath();
		stem.addPolygon(QPolygonF({
			QPointF(42., 46.),
			QPointF(53., 57.),
			QPointF(42., 68.),
			QPointF(34., 68.),
			QPointF(34., 76.),
			QPointF(26., 76.),
			QPointF(26., 84.),
			QPointF(22., 90.),
			QPointF(8., 90.),
			QPointF(8., 80.),
		}));
		stem.closeSubpath();
		auto random = QRandomGenerator(9);
		const auto next = [&] { return random.generateDouble(); };
		while (_grains.size() < 2600) {
			const auto x = next() * 100.;
			const auto y = next() * 100.;
			const auto point = QPointF(x, y);
			if (!path.contains(point) && !stem.contains(point)) {
				continue;
			}
			const auto light = Clamp(1.15 - (x + y) / 190.);
			_grains.push_back({
				.x = x,
				.y = y,
				.start = next() * 480.,
				.reach = next(),
				.turn = next() * 2. * kPi,
				.opacity = .35 + light * .65 * (.6 + next() * .4),
				.size = (next() < .2) ? 1.5 : 1.,
			});
		}
	}

	const bool _calm = false;
	std::vector<Grain> _grains;
	QTimer _timer;
	QElapsedTimer _clock;
	Canvas _canvas;

};

class Cover final : public Ui::AbstractButton {
public:
	Cover(QWidget *parent, const QString &text, const QFont &font, bool calm)
	: AbstractButton(parent)
	, _text(text)
	, _font(font)
	, _calm(calm) {
		setAccessibleName(text);
		auto random = QRandomGenerator(13);
		const auto next = [&] { return random.generateDouble(); };
		_grains.reserve(3600);
		for (auto i = 0; i != 3600; ++i) {
			_grains.push_back({ next(), next(), next(), next() * 2. * kPi });
		}
		setClickedCallback([=] { open(); });
		connect(&_timer, &QTimer::timeout, this, [=] {
			if (_opening && _clock.elapsed() >= kOpen) {
				_timer.stop();
				hide();
				return;
			}
			update();
		});
	}

protected:
	void showEvent(QShowEvent *e) override {
		if (!_calm) {
			_clock.start();
			_timer.start(kFrame * 2);
		}
	}
	void hideEvent(QHideEvent *e) override {
		_timer.stop();
	}
	void paintEvent(QPaintEvent *e) override {
		const auto time = _calm ? 0. : double(_clock.elapsed());
		const auto away = _opening ? Clamp(time / kOpen) : 0.;
		auto p = QPainter(this);
		p.setRenderHint(QPainter::Antialiasing);
		p.setPen(Qt::NoPen);
		p.setBrush(Ui::Sand::Hover());
		p.setOpacity(1. - Smooth(away * 1.7));
		p.drawRoundedRect(rect(), 14., 14.);
		p.setOpacity(1.);

		_canvas.begin(size(), devicePixelRatioF());
		const auto color = Ui::Sand::Fg().rgb();
		for (const auto &grain : _grains) {
			const auto blow = Smooth(away * 1.5 - grain.x * .5);
			const auto x = 5. + grain.x * (width() - 10.)
				+ blow * (60. + grain.lucky * 90.);
			const auto y = 5. + grain.y * (height() - 10.)
				- std::sin(grain.turn) * blow * 40.;
			const auto live = .5
				+ .5 * std::sin(grain.turn + time * .0022 * (1. + grain.lucky));
			_canvas.dot(
				x,
				y,
				color,
				(.12 + .5 * live * grain.lucky) * (1. - blow),
				(grain.lucky > .8) ? 1.5 : 1.);
		}
		_canvas.paint(p);

		const auto metrics = QFontMetrics(_font);
		const auto high = metrics.height() + 20;
		const auto wide = metrics.horizontalAdvance(_text) + high + 8;
		const auto pill = QRectF(
			(width() - wide) / 2.,
			(height() - high) / 2.,
			wide,
			high);
		p.setOpacity((1. - Smooth(away * 3.)) * (isOver() ? .9 : 1.));
		p.setBrush(Ui::Sand::Fg());
		p.drawRoundedRect(pill, high / 2., high / 2.);
		p.setPen(Ui::Sand::Bg());
		p.setFont(_font);
		p.drawText(pill, Qt::AlignCenter, _text);
	}
	void onStateChanged(State was, StateChangeSource source) override {
		update();
	}

private:
	static constexpr auto kOpen = 720;

	struct Grain {
		double x = 0.;
		double y = 0.;
		double lucky = 0.;
		double turn = 0.;
	};

	void open() {
		if (_opening) {
			return;
		} else if (_calm) {
			hide();
			return;
		}
		_opening = true;
		_clock.restart();
		_timer.start(kFrame);
	}

	const QString _text;
	const QFont _font;
	const bool _calm = false;
	std::vector<Grain> _grains;
	QTimer _timer;
	QElapsedTimer _clock;
	Canvas _canvas;
	bool _opening = false;

};

} // namespace

QWidget *MakeDiamond(
		QWidget *parent,
		double hole,
		bool calm,
		std::function<void()> past) {
	return new Diamond(parent, hole, calm, std::move(past));
}

void FlyDigits(
		QWidget *parent,
		const QRect &card,
		double radius,
		const QString &text,
		const QFont &font,
		const QColor &back,
		const QColor &color,
		bool out) {
	static auto Now = QPointer<QWidget>();
	if (text.isEmpty() || card.isEmpty() || !parent->isVisible()) {
		return;
	} else if (const auto old = Now.data()) {
		old->hide();
		old->deleteLater();
	}
	const auto digits = new Digits(
		parent,
		card,
		radius,
		text,
		font,
		back,
		color,
		out);
	Now = digits;
	digits->show();
	digits->raise();
}

Ui::AbstractButton *MakeAction(
		QWidget *parent,
		const QString &text,
		const QFont &font,
		bool up) {
	return new Action(parent, text, font, up);
}

QWidget *MakeKey(QWidget *parent, bool calm) {
	return new Key(parent, calm);
}

Ui::AbstractButton *MakeCover(
		QWidget *parent,
		const QString &text,
		const QFont &font,
		bool calm) {
	return new Cover(parent, text, font, calm);
}

} // namespace SandCard
