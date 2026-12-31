/*
Sandgram: the New Year. By woyd (@alacud).
License: GPL-3.0-or-later with OpenSSL exception, same as Telegram Desktop.
*/
#include "ui/effects/sand_newyear.h"

#include <QtGui/QColor>
#include <QtGui/QLinearGradient>

#include "ui/effects/sand.h"
#include "ui/effects/sand_over.h"

#include <QtCore/QDateTime>
#include <QtCore/QElapsedTimer>
#include <QtCore/QEvent>
#include <QtCore/QPointer>
#include <QtCore/QRandomGenerator>
#include <QtCore/QSettings>
#include <QtCore/QTimer>
#include <QtGui/QFontMetrics>
#include <QtGui/QKeyEvent>
#include <QtGui/QMouseEvent>
#include <QtGui/QPainter>
#include <QtGui/QPainterPath>
#include <QtGui/QRadialGradient>
#include <QtWidgets/QWidget>

#include <algorithm>
#include <cmath>
#include <map>
#include <vector>

namespace SandNewYear {
namespace {

constexpr auto kTwoPi = 6.28318530718;
constexpr auto kCount = 10;
constexpr auto kYearMs = 13000;
constexpr auto kFadeMs = 900;

[[nodiscard]] QSettings Stored() {
	return QSettings(QStringLiteral("woyd"), QStringLiteral("Sandgram"));
}

[[nodiscard]] double Soft(double from, double till, double value) {
	const auto t = std::clamp((value - from) / (till - from), 0., 1.);
	return t * t * (3. - 2. * t);
}

// The light is added, so many grains in one place shine.
void Put(QImage &to, double x, double y, double light) {
	const auto left = int(std::floor(x)), top = int(std::floor(y));
	if (left < 0
		|| top < 0
		|| left + 1 >= to.width()
		|| top + 1 >= to.height()
		|| light <= 0.) {
		return;
	}
	const auto fx = x - left, fy = y - top;
	const auto full = std::min(light, 1.) * 255.;
	const auto add = [&](int dx, int dy, double part) {
		const auto pixel = to.scanLine(top + dy) + (left + dx) * 4;
		const auto value = int(full * part);
		for (auto i = 0; i != 3; ++i) {
			pixel[i] = uchar(std::min(255, int(pixel[i]) + value));
		}
	};
	add(0, 0, (1. - fx) * (1. - fy));
	add(1, 0, fx * (1. - fy));
	add(0, 1, (1. - fx) * fy);
	add(1, 1, fx * fy);
}

// Places of sand inside of the letters. The width of all is 1 or less and
// the height is not more than the given one, the center is in zero.
[[nodiscard]] std::vector<QPointF> Letters(
		const QString &text,
		int count,
		double height) {
	auto font = QFont();
	font.setBold(true);
	font.setPixelSize(200);
	const auto metrics = QFontMetrics(font);
	const auto wide = std::max(metrics.horizontalAdvance(text), 1);
	auto image = QImage(
		wide + 40,
		metrics.height() + 20,
		QImage::Format_Grayscale8);
	image.fill(Qt::black);
	{
		auto p = QPainter(&image);
		p.setRenderHint(QPainter::Antialiasing);
		p.setFont(font);
		p.setPen(Qt::white);
		p.drawText(image.rect(), Qt::AlignCenter, text);
	}
	auto inside = std::vector<QPoint>();
	auto top = image.height(), bottom = 0;
	for (auto y = 0; y != image.height(); ++y) {
		const auto line = image.constScanLine(y);
		for (auto x = 0; x != image.width(); ++x) {
			if (line[x] > 127) {
				inside.push_back({ x, y });
				top = std::min(top, y);
				bottom = std::max(bottom, y);
			}
		}
	}
	auto result = std::vector<QPointF>(count);
	if (inside.empty()) {
		return result;
	}
	const auto tall = std::max(bottom - top, 1);
	const auto scale = std::min(1. / wide, height / tall);
	const auto center = QPointF(image.width() / 2., (top + bottom) / 2.);
	auto random = QRandomGenerator(quint32(2027 + count));
	for (auto &point : result) {
		const auto &pixel = inside[random.bounded(int(inside.size()))];
		point = (QPointF(pixel)
			+ QPointF(random.generateDouble(), random.generateDouble())
			- center) * scale;
	}
	return result;
}

struct Rocket {
	QPointF from;
	QPointF to;
	double start = 0.; // Seconds after the year has appeared.
	double radius = 0.;
	int kind = 0;
	quint32 seed = 0;
};

class Night final : public QWidget {
public:
	Night(QWidget *body, bool countdown);

protected:
	bool eventFilter(QObject *object, QEvent *e) override;
	void paintEvent(QPaintEvent *e) override;
	void mousePressEvent(QMouseEvent *e) override;
	void keyPressEvent(QKeyEvent *e) override;

private:
	void finish();
	void render();
	void paintLetters(double seconds);
	void paintRockets(double seconds);

	const bool _countdown = false;
	const int _grains = 0;
	std::vector<std::vector<QPointF>> _words; // 10, 9 ... 1, the year.
	std::vector<Rocket> _rockets;
	QImage _frame;
	QTimer _timer;
	QElapsedTimer _clock;
	qint64 _closing = -1;

};

QPointer<Night> Shown;

[[nodiscard]] QString Key(Thing thing) {
	switch (thing) {
	case Thing::Garland: return QStringLiteral("nyGarland");
	case Thing::Drifts: return QStringLiteral("nyDrifts");
	case Thing::Hat: return QStringLiteral("nyHat");
	}
	return QString();
}

[[nodiscard]] std::map<Thing, bool> &States() {
	static auto Result = [] {
		auto result = std::map<Thing, bool>();
		for (const auto thing : {
			Thing::Garland,
			Thing::Drifts,
			Thing::Hat }) {
			result[thing] = Stored().value(Key(thing), true).toBool();
		}
		return result;
	}();
	return Result;
}

class Lamps final : public QWidget {
public:
	explicit Lamps(QWidget *widget) : QWidget(widget) {
		setAttribute(Qt::WA_TransparentForMouseEvents);
		setAttribute(Qt::WA_NoSystemBackground);
		setFocusPolicy(Qt::NoFocus);
		setObjectName(QStringLiteral("sandLamps"));
		widget->installEventFilter(this);
		_clock.start();
		_timer.callOnTimeout(this, [this] {
			if (!On(Thing::Garland)) {
				hide();
			} else if (isHidden()) {
				place();
				show();
			} else if (window()->isActiveWindow()) {
				if (!SandOver::Above(this).intersects(_region)
					&& !_layer.frame(
						{ _region.begin(), _region.end() },
						[this](QPainter &p) { paint(p); })) {
					update(_region);
				}
			}
		});
		_timer.start(Ui::Sand::Weak() ? 400 : 160);
		place();
		setVisible(On(Thing::Garland));
	}

protected:
	bool eventFilter(QObject *object, QEvent *e) override {
		if (object == parentWidget()) {
			if (e->type() == QEvent::Resize) {
				place();
			} else if (e->type() == QEvent::ChildAdded) {
				QTimer::singleShot(1, this, [this] { raise(); });
			}
		}
		return QWidget::eventFilter(object, e);
	}
	void paintEvent(QPaintEvent *e) override {
		auto p = QPainter(this);
		_layer.painted(
			p,
			e->region(),
			{ _region.begin(), _region.end() });
		paint(p);
	}

private:
	void paint(QPainter &p) {
		p.setRenderHint(QPainter::Antialiasing);
		const auto unit = _unit;
		auto wire = Ui::Sand::Sub();
		wire.setAlphaF(0.4);
		p.setPen(QPen(wire, unit * 0.8));
		p.setBrush(Qt::NoBrush);
		p.drawPath(_wire);
		p.setPen(Qt::NoPen);
		const auto fg = Ui::Sand::Fg();
		const auto time = _clock.elapsed() / 1000.;
		const auto color = [&](double alpha) {
			auto result = fg;
			result.setAlphaF(alpha);
			return result;
		};
		// One picture of the light for all the lamps.
		const auto radius = unit * 7.;
		const auto ratio = devicePixelRatioF();
		const auto side = int(std::ceil(radius * 2. * ratio));
		if (_glow.width() != side || _glowColor != fg) {
			_glowColor = fg;
			_glow = QImage(side, side, QImage::Format_ARGB32_Premultiplied);
			_glow.fill(Qt::transparent);
			auto q = QPainter(&_glow);
			auto glow = QRadialGradient(
				QPointF(side / 2., side / 2.),
				side / 2.);
			glow.setColorAt(0., color(0.5));
			glow.setColorAt(1., color(0.));
			q.fillRect(_glow.rect(), glow);
		}
		p.setRenderHint(QPainter::SmoothPixmapTransform);
		const auto clip = QRectF(p.clipBoundingRect());
		for (auto i = 0; i != int(_lamps.size()); ++i) {
			// Three waves, every third lamp is brighter.
			const auto wave = 0.5
				+ 0.5 * std::sin(time * 2.2 - (i % 3) * kTwoPi / 3.);
			const auto light = 0.18 + 0.82 * wave * wave;
			const auto center = _lamps[i];
			const auto place = QRectF(
				center - QPointF(radius, radius),
				QSizeF(radius, radius) * 2.);
			if (!clip.isEmpty() && !clip.intersects(place)) {
				continue;
			}
			p.setOpacity(light);
			p.drawImage(place, _glow);
			p.setOpacity(1.);
			p.setBrush(color(0.25 + 0.75 * light));
			p.drawEllipse(center, unit * 1.9, unit * 1.9);
		}
	}

private:
	void place() {
		setGeometry(parentWidget()->rect());
		_unit = std::max(Ui::Sand::Gap() / 6., 1.);
		const auto inner = QRectF(rect()).marginsRemoved({
			_unit * 3.,
			_unit * 6.,
			_unit * 5.,
			_unit * 14. });
		_lamps.clear();
		_region = QRegion();
		_wire = QPainterPath();
		if (inner.width() < _unit * 90. || inner.height() < _unit * 90.) {
			setMask(QRegion(0, 0, 1, 1));
			return;
		}
		_wire.addRoundedRect(inner, _unit * 23., _unit * 23.);
		const auto length = _wire.length();
		const auto count = std::max(int(length / (_unit * 25.) / 3.), 1) * 3;
		for (auto i = 0; i != count; ++i) {
			const auto center = _wire.pointAtPercent(i / double(count));
			_lamps.push_back(center);
			const auto r = _unit * 7.;
			_region += QRectF(
				center - QPointF(r, r),
				QSizeF(r, r) * 2.).toAlignedRect();
		}
		// The middle belongs to the list, it is not painted twice.
		const auto middle = inner.marginsRemoved({
			_unit * 8.,
			_unit * 8.,
			_unit * 8.,
			_unit * 8. }).toAlignedRect();
		setMask(QRegion(rect()).subtracted(middle) + _region);
		raise();
	}

	SandOver::Layer _layer{ this };
	std::vector<QPointF> _lamps;
	QPainterPath _wire;
	QRegion _region;
	QImage _glow;
	QColor _glowColor;
	QTimer _timer;
	QElapsedTimer _clock;
	double _unit = 1.;

};

Night::Night(QWidget *body, bool countdown)
: QWidget(body)
, _countdown(countdown)
, _grains(Ui::Sand::Weak() ? 6000 : 15000) {
	setFocusPolicy(Qt::StrongFocus);
	setAccessibleName(Ui::Sand::Word("Happy New Year", "С Новым годом"));
	setGeometry(body->rect());
	body->installEventFilter(this);
	if (_countdown) {
		for (auto i = kCount; i != 0; --i) {
			_words.push_back(Letters(QString::number(i), _grains, 0.34));
		}
	}
	_words.push_back(Letters(QString::number(Year()), _grains, 0.34));

	auto &random = *QRandomGenerator::global();
	const auto r = [&] { return random.generateDouble(); };
	auto when = 0.7;
	while (when < kYearMs / 1000. - 2.6) {
		const auto x = 0.1 + r() * 0.8;
		_rockets.push_back({
			.from = QPointF(x + (r() - 0.5) * 0.12, 1.02),
			.to = QPointF(x, 0.12 + r() * 0.24),
			.start = when,
			.radius = 0.13 + r() * 0.1,
			.kind = int(r() * 3.),
			.seed = random.generate(),
		});
		when += (when > 7.5) ? (0.16 + r() * 0.2) : (0.35 + r() * 0.6);
	}
	_clock.start();
	_timer.setTimerType(Qt::PreciseTimer);
	_timer.setInterval(Ui::Sand::Weak() ? 33 : 16);
	_timer.callOnTimeout(this, [this] {
		const auto full = (_countdown ? kCount * 1000 : 0) + kYearMs;
		if (_closing < 0 && _clock.elapsed() > full) {
			finish();
		} else if (_closing >= 0
			&& _clock.elapsed() - _closing > kFadeMs) {
			_timer.stop();
			hide();
			deleteLater();
			return;
		}
		update();
	});
	_timer.start();
	show();
	raise();
}

bool Night::eventFilter(QObject *object, QEvent *e) {
	if (object == parentWidget() && e->type() == QEvent::Resize) {
		setGeometry(parentWidget()->rect());
	}
	return QWidget::eventFilter(object, e);
}

void Night::finish() {
	if (_closing < 0) {
		_closing = _clock.elapsed();
		// The chat gets the keyboard back at once.
		setAttribute(Qt::WA_TransparentForMouseEvents);
	}
}

void Night::mousePressEvent(QMouseEvent *) {
	finish();
}

void Night::keyPressEvent(QKeyEvent *e) {
	if (e->key() == Qt::Key_Escape) {
		finish();
	} else {
		e->ignore();
	}
}

void Night::paintLetters(double seconds) {
	const auto w = double(_frame.width()), h = double(_frame.height());
	const auto size = std::min(w * 0.74, h * 1.35);
	const auto last = int(_words.size()) - 1;
	const auto index = std::clamp(int(seconds), 0, last);
	const auto part = seconds - index;
	const auto &now = _words[index];
	const auto &was = _words[std::max(index - 1, 0)];
	const auto year = (index == last);
	const auto after = year ? part : 0.;
	const auto bright = (_frame.devicePixelRatio() > 1.4) ? 1. : 0.8;
	for (auto i = 0; i != _grains; ++i) {
		const auto seed = ((i * 7919) % _grains) / double(_grains);
		const auto other = ((i * 104729) % _grains) / double(_grains);
		auto point = now[i];
		auto light = 0.35 + 0.65 * other;
		if (index == 0 && part < 1.) {
			// Sand comes from everywhere.
			const auto e = Soft(0., 0.62, part - seed * 0.3);
			const auto angle = other * kTwoPi + (1. - e) * 1.6;
			point += QPointF(std::cos(angle), std::sin(angle) * 0.7)
				* (1. - e) * (0.35 + seed * 0.5);
			light *= e;
		} else if (part < 1.) {
			const auto e = Soft(0., 0.42, part - seed * 0.22);
			const auto middle = std::sin(3.14159 * e);
			const auto angle = seed * kTwoPi + e * 2.4;
			point = was[i] + (now[i] - was[i]) * e
				+ QPointF(std::cos(angle), std::sin(angle))
					* middle * (0.02 + other * 0.09);
		}
		if (year) {
			// The year breathes, and at last it falls down.
			point.ry() += std::sin(after * 1.7 + point.x() * 5.) * 0.004;
			const auto fall = Soft(0., 2.2, after - 10.4 - seed * 1.2);
			point += QPointF((other - 0.5) * 0.25, 0.5 + other * 0.3)
				* fall * fall;
			light *= 1. - fall;
			light *= 1.1 + 0.3 * std::sin(after * 5. + other * 40.);
		}
		const auto x = w / 2. + point.x() * size;
		const auto y = h * (year ? 0.56 : 0.48) + point.y() * size;
		Put(_frame, x, y, light * bright);
		if (year || i % 3 == 0) {
			Put(_frame, x + 1., y, light * bright * 0.8);
			Put(_frame, x, y + 1., light * bright * 0.8);
		}
	}
}

void Night::paintRockets(double seconds) {
	constexpr auto kUp = 0.75;
	constexpr auto kLife = 2.5;
	const auto w = double(_frame.width()), h = double(_frame.height());
	const auto unit = std::min(w, h * 1.4);
	const auto sparks = Ui::Sand::Weak() ? 380 : 1000;
	for (const auto &rocket : _rockets) {
		const auto t = seconds - rocket.start;
		if (t < 0. || t > kUp + kLife) {
			continue;
		}
		auto random = QRandomGenerator(rocket.seed);
		const auto r = [&] { return random.generateDouble(); };
		if (t < kUp) {
			for (auto i = 0; i != 46; ++i) {
				const auto back = std::max(t - i * 0.006, 0.) / kUp;
				const auto e = 1. - (1. - back) * (1. - back);
				const auto place = rocket.from + (rocket.to - rocket.from) * e;
				Put(
					_frame,
					place.x() * w + (r() - 0.5) * i * 0.09,
					place.y() * h + (r() - 0.5) * 2.,
					(1. - i / 46.) * 0.9);
			}
			continue;
		}
		const auto live = (t - kUp) / kLife;
		const auto open = 1. - std::pow(1. - std::min(live * 1.5, 1.), 3.);
		const auto rays = 18 + int(rocket.seed % 9);
		const auto center = QPointF(rocket.to.x() * w, rocket.to.y() * h);
		const auto radius = rocket.radius * unit;
		for (auto i = 0; i != sparks; ++i) {
			auto angle = r() * kTwoPi;
			auto far1 = 1.;
			if (rocket.kind == 0) {
				angle = std::floor(r() * rays) / rays * kTwoPi
					+ (r() - 0.5) * 0.05;
				far1 = 0.25 + 0.75 * std::sqrt(r());
			} else if (rocket.kind == 1) {
				far1 = std::sqrt(1. - std::pow(r() * 2. - 1., 2.));
			} else {
				far1 = (r() < 0.3) ? (0.45 + r() * 0.05) : (0.93 + r() * 0.07);
			}
			const auto late = r();
			const auto q = radius * far1 * open;
			const auto x = center.x() + std::cos(angle) * q;
			const auto y = center.y()
				+ std::sin(angle) * q
				+ live * live * radius * (0.35 + 0.25 * late);
			const auto blink = 0.65
				+ 0.35 * std::sin(live * 60. * late + late * 90.);
			const auto light = (1. - Soft(0.35 + late * 0.35, 1., live))
				* (0.55 + 0.45 * r())
				* blink
				* 1.5;
			Put(_frame, x, y, light);
			Put(_frame, x + 1., y, light * 0.8);
			if (i % 2) {
				Put(_frame, x, y + 1., light * 0.8);
				Put(_frame, x + 1., y + 1., light * 0.6);
			}
		}
	}
}

void Night::render() {
	const auto ratio = devicePixelRatioF();
	const auto pixels = size() * ratio;
	if (_frame.size() != pixels) {
		_frame = QImage(pixels, QImage::Format_RGB32);
		_frame.setDevicePixelRatio(ratio);
	}
	_frame.fill(Qt::black);
	const auto seconds = _clock.elapsed() / 1000.;
	const auto year = seconds - (_countdown ? kCount : 0);
	if (year > 0.) {
		paintRockets(year);
	}
	paintLetters(seconds);
}

void Night::paintEvent(QPaintEvent *) {
	const auto elapsed = _clock.elapsed();
	const auto shown = (_closing >= 0)
		? (1. - Soft(0., kFadeMs, elapsed - _closing))
		: Soft(0., 500., elapsed);
	if (shown <= 0. || size().isEmpty()) {
		return;
	}
	render();
	auto p = QPainter(this);
	p.setOpacity(shown);
	p.drawImage(0, 0, _frame);

	const auto year = (elapsed / 1000.) - (_countdown ? kCount : 0);
	const auto words = Soft(1.2, 2.2, year) * (1. - Soft(10.4, 11.4, year));
	if (words > 0.) {
		auto font = this->font();
		font.setBold(true);
		font.setPixelSize(std::clamp(width() / 38, 16, 30));
		p.setFont(font);
		p.setOpacity(shown * words);
		p.setPen(Qt::white);
		p.drawText(
			QRect(0, height() * 3 / 4, width(), height() / 8),
			Qt::AlignCenter,
			Ui::Sand::Word("Happy New Year", "С Новым годом"));
	}
}

} // namespace

bool Season(const QDate &date) {
	return (date.month() == 12 && date.day() >= 15)
		|| (date.month() == 1 && date.day() <= 14);
}

bool Season() {
	// The holidays are over, only the snow is left.
	return false;
}

int Year() {
	const auto date = QDate::currentDate();
	return date.year() + ((date.month() == 12) ? 1 : 0);
}

bool On(Thing thing) {
	return States()[thing]
		&& ((thing == Thing::Drifts)
			? (Ui::Sand::Winter() > 0)
			: Season());
}

void SetOn(Thing thing, bool enabled) {
	States()[thing] = enabled;
	Stored().setValue(Key(thing), enabled);
}

void Garland(QWidget *widget) {
	if (Season()) {
		new Lamps(widget);
	}
}

void PaintHat(QPainter &p, const QRectF &circle, double top) {
	const auto r = circle.width() / 2.;
	p.save();
	p.setRenderHint(QPainter::Antialiasing);
	p.translate(circle.center());
	p.rotate(-20.);
	auto line = QPen(QColor(0, 0, 0, 120));
	line.setWidthF(std::max(r * 0.02, 0.6));
	p.setPen(line);
	p.setBrush(QColor(218, 218, 223));
	if (circle.y() - top < r * 0.76) {
		// The hat is lower where there is no place above the photo.
		const auto scale = 0.8;
		p.translate(-r * 0.12 * (1. - scale), -r * 0.88 * (1. - scale));
		p.scale(scale, scale);
	}
	auto body = QPainterPath(QPointF(-r * 0.7, -r * 0.7));
	body.quadTo(QPointF(-r * 0.3, -r * 1.62), QPointF(r * 0.72, -r * 1.4));
	body.quadTo(QPointF(r * 0.46, -r * 1.12), QPointF(r * 0.7, -r * 0.7));
	body.closeSubpath();
	p.drawPath(body);
	p.setBrush(Qt::white);
	p.drawRoundedRect(
		QRectF(-r * 0.86, -r * 0.88, r * 1.72, r * 0.32),
		r * 0.16,
		r * 0.16);
	p.drawEllipse(QPointF(r * 0.76, -r * 1.38), r * 0.17, r * 0.17);
	p.restore();
}

void PaintDrift(
		QPainter &p,
		const QRectF &bubble,
		quint64 id,
		bool touched) {
	constexpr auto kGrow = 90000.;
	static auto Clock = [] {
		auto result = QElapsedTimer();
		result.start();
		return result;
	}();
	static auto Swept = std::map<quint64, qint64>();
	const auto now = Clock.elapsed();
	if (Swept.size() > 4000) {
		Swept.clear();
	}
	// Every message begins at its own time.
	const auto seed = (id * 2654435761ULL) >> 7;
	auto i = Swept.find(id);
	if (i == Swept.end()) {
		i = Swept.emplace(id, now - qint64(seed % 40000)).first;
	} else if (touched) {
		i->second = now;
	}
	const auto level = std::min((now - i->second) / kGrow, 1.);
	const auto unit = std::max(Ui::Sand::Gap() / 6., 1.);
	const auto tall = unit * 6.5 * level * (0.75 + (seed % 100) / 400.);
	if (tall < unit * 0.6 || bubble.width() < unit * 40.) {
		return;
	}
	const auto side = unit * 9.;
	const auto left = bubble.x() + side;
	const auto wide = bubble.width() - 2. * side;
	const auto top = bubble.y() + unit * 1.2;
	const auto phase = double(seed % 63) / 10.;
	auto path = QPainterPath(QPointF(left, top));
	constexpr auto kSteps = 22;
	for (auto j = 1; j != kSteps; ++j) {
		const auto t = j / double(kSteps);
		const auto hill = std::pow(std::sin(t * 3.14159), 0.45);
		const auto wave = 0.8
			+ 0.2 * std::sin(t * 8. + phase)
			+ 0.1 * std::sin(t * 19. + phase * 2.);
		path.lineTo(left + wide * t, top - tall * hill * wave);
	}
	path.lineTo(left + wide, top);
	path.quadTo(
		QPointF(left + wide / 2., top + unit * 2.2 * level),
		QPointF(left, top));
	p.save();
	p.setRenderHint(QPainter::Antialiasing);
	p.setPen(QPen(QColor(0, 0, 0, 40), unit * 0.6));
	p.setBrush(QColor(255, 255, 255));
	p.drawPath(path);
	p.restore();
}

void Show(QWidget *body, bool countdown) {
	if (!body || Shown) {
		return;
	}
	Shown = new Night(body, countdown);
}

void Watch(QWidget *body) {
	if (!body || !Season() || body->property("sandNewYear").toBool()) {
		return;
	}
	body->setProperty("sandNewYear", true);
	if (!qEnvironmentVariableIsEmpty("SANDGRAM_DEMO")) {
		return;
	}
	const auto key = QStringLiteral("newYearSeen");
	const auto weak = QPointer<QWidget>(body);
	const auto now = QDateTime::currentDateTime();
	const auto date = now.date();
	if (date.month() == 1
		&& date.day() <= 14
		&& Stored().value(key).toInt() < date.year()) {
		QTimer::singleShot(2500, body, [=] {
			if (Stored().value(key).toInt() < date.year()) {
				Stored().setValue(key, date.year());
				Show(weak, false);
			}
		});
	}
	// The clock is looked at from time to time, a computer may sleep.
	const auto timer = new QTimer(body);
	timer->callOnTimeout(body, [=] {
		const auto now = QDateTime::currentDateTime();
		const auto year = now.date().year() + 1;
		const auto left = now.secsTo(QDateTime(QDate(year, 1, 1), QTime()));
		timer->setInterval((left > 120) ? 60000 : 200);
		if (left <= kCount && left > 0) {
			if (weak->window()->isVisible()
				&& Stored().value(key).toInt() < year) {
				Stored().setValue(key, year);
				Show(weak, true);
			}
		}
	});
	timer->start(1000);
}

void PaintTree(QPainter &p, const QRectF &rect, double turn, int grains) {
	const auto ratio = p.device()->devicePixelRatioF();
	auto image = QImage(
		(rect.size() * ratio).toSize(),
		QImage::Format_ARGB32_Premultiplied);
	image.fill(Qt::black);
	auto random = QRandomGenerator(77);
	const auto r = [&] { return random.generateDouble(); };
	const auto w = double(image.width()), h = double(image.height());
	const auto top = h * 0.1, tall = h * 0.76;
	const auto wide = std::min(w * 0.48, h * 0.42);
	const auto radius = [&](double t) {
		const auto step = std::fmod(t * 4., 1.);
		return (0.08 + t * 0.92) * wide * (0.6 + 0.4 * step);
	};
	for (auto i = 0; i != grains; ++i) {
		const auto t = std::pow(r(), 0.62);
		const auto a = r() * kTwoPi;
		const auto front = std::sin(a);
		const auto q = radius(t) * (0.55 + 0.45 * std::sqrt(r()));
		Put(
			image,
			w / 2. + std::cos(a) * q,
			top + t * tall + front * q * 0.17,
			((front > 0.) ? 0.6 : 0.22)
				* (0.35 + 0.65 * r())
				* (0.55 + 0.65 * std::fmod(t * 4., 1.)));
	}
	for (auto i = 0; i != grains / 6; ++i) {
		const auto t = 0.06 + 0.94 * i * 6. / grains;
		const auto a = t * kTwoPi * 4.6 + turn;
		if (std::sin(a) < -0.1) {
			continue;
		}
		const auto q = (0.08 + t * 0.92) * wide * 0.84;
		const auto x = w / 2. + std::cos(a) * q + (r() - 0.5) * 2. * ratio;
		const auto y = top + t * tall
			+ std::sin(a) * q * 0.17
			+ (r() - 0.5) * 2. * ratio;
		Put(image, x, y, 0.95);
		Put(image, x + 1., y, 0.7);
	}
	for (auto i = 0; i != grains / 30; ++i) {
		Put(
			image,
			w / 2. + (r() - 0.5) * wide * 0.16,
			top + tall + h * (0.03 + 0.09 * r()),
			0.5 * r() + 0.2);
	}
	for (auto i = 0; i != grains / 9; ++i) {
		const auto a = r() * kTwoPi;
		const auto ray = std::pow(std::abs(std::cos(a * 2.5)), 3.);
		const auto q = r() * r() * h * 0.075 * (0.3 + 0.7 * ray);
		Put(
			image,
			w / 2. + std::cos(a + 0.314) * q,
			top - h * 0.01 + std::sin(a + 0.314) * q,
			0.9);
	}
	image.setDevicePixelRatio(ratio);
	const auto was = p.compositionMode();
	p.setCompositionMode(QPainter::CompositionMode_Plus);
	p.drawImage(rect.topLeft(), image);
	p.setCompositionMode(was);
}

QImage Card(const QString &name, const QString &words) {
	constexpr auto kSide = 1080;
	auto result = QImage(kSide, kSide, QImage::Format_RGB32);
	result.fill(QColor(8, 8, 10));
	auto random = QRandomGenerator(5);
	const auto r = [&] { return random.generateDouble(); };
	const auto text = name.trimmed().left(24);
	if (!text.isEmpty()) {
		for (const auto &point : Letters(text, 26000, 0.2)) {
			const auto x = kSide / 2. + point.x() * kSide * 0.8;
			const auto y = 800. + point.y() * kSide * 0.8;
			const auto light = 0.3 + 0.7 * r();
			Put(result, x, y, light);
			Put(result, x + 1., y, light * 0.8);
			Put(result, x, y + 1., light * 0.8);
		}
	}
	for (auto i = 0; i != 260; ++i) {
		const auto x = r() * kSide, y = r() * kSide * 0.68;
		const auto light = 0.15 + 0.6 * r() * r();
		const auto pixels = 1 + int(r() * 3.);
		for (auto j = 0; j != pixels; ++j) {
			Put(result, x + j % 2, y + j / 2, light);
		}
	}
	auto p = QPainter(&result);
	p.setRenderHint(QPainter::Antialiasing);
	p.setRenderHint(QPainter::TextAntialiasing);
	const auto high = text.isEmpty() ? 800. : 640.;
	PaintTree(p, QRectF((kSide - 760) / 2., 40., 760., high), 0.4, 42000);
	auto font = QFont();
	font.setPixelSize(38);
	p.setFont(font);
	p.setPen(QColor(200, 200, 205));
	p.drawText(
		QRect(90, 900, kSide - 180, 130),
		Qt::AlignCenter | Qt::TextWordWrap,
		words.trimmed().left(120));
	return result;
}

} // namespace SandNewYear
