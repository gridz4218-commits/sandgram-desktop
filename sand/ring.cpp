/*
Sandgram: the sand that flies around the photo in a profile.
By woyd (@alacud).
License: GPL-3.0-or-later with OpenSSL exception, same as Telegram Desktop.
*/
#include "ui/effects/sand_ring.h"

#include <QtGui/QPainter>

#include <algorithm>
#include <cmath>
#include <vector>

namespace SandRing {
namespace {

constexpr auto kFull = 6.2831853f;
constexpr auto kGrains = 2400;
constexpr auto kSlowGrains = 1100;
// In radiuses of the photo. The place above the photo and the place up to
// the name are nearly the same, a wider ring would be cut from two sides.
constexpr auto kSpread = 0.3f;
constexpr auto kWave = 1.7; // Seconds.

struct Grain {
	float angle = 0.f;
	float distance = 0.f;
	float speed = 0.f;
	float phase = 0.f;
	float light = 0.f;
	float late = 0.f;
};

// Everything that does not change is counted once.
[[nodiscard]] const std::vector<Grain> &Grains() {
	static const auto Result = [] {
		auto seed = quint32(20261227);
		const auto random = [&] {
			seed = seed * 1664525u + 1013904223u;
			return (seed >> 8) / float(1 << 24);
		};
		auto list = std::vector<Grain>(kGrains);
		for (auto &grain : list) {
			const auto a = random();
			const auto spread = a * std::sqrt(a);
			const auto left = 1.f - spread;
			grain.angle = random() * kFull;
			grain.distance = 1.05f + spread * kSpread;
			grain.speed = 0.52f / (grain.distance * grain.distance);
			grain.phase = random() * kFull;
			grain.light = (0.25f + 0.75f * random()) * left * left;
			grain.late = random() * 0.12f;
		}
		return list;
	}();
	return Result;
}

[[nodiscard]] float Ease(float value) {
	value = std::clamp(value, 0.f, 1.f);
	return value * value * (3.f - 2.f * value);
}

struct Light {
	float r = 0.f, g = 0.f, b = 0.f;
};

// A grain lies between four pixels, the image has premultiplied colors.
void Put(
		QRgb *bits,
		int side,
		float x,
		float y,
		float light,
		const Light &color) {
	x -= 0.5f;
	y -= 0.5f;
	const auto left = int(std::floor(x));
	const auto top = int(std::floor(y));
	if (left < 0
		|| top < 0
		|| left + 1 >= side
		|| top + 1 >= side) {
		return;
	}
	const auto fx = x - left;
	const auto fy = y - top;
	const auto put = [&](QRgb &pixel, float part) {
		const auto alpha = int(255.f * std::min(light * part, 1.f));
		if (alpha <= qAlpha(pixel)) {
			return;
		}
		pixel = qRgba(
			int(color.r * alpha),
			int(color.g * alpha),
			int(color.b * alpha),
			alpha);
	};
	const auto line = bits + top * side + left;
	const auto next = line + side;
	put(line[0], (1.f - fx) * (1.f - fy) * 1.5f);
	put(line[1], fx * (1.f - fy) * 1.5f);
	put(next[0], (1.f - fx) * fy * 1.5f);
	put(next[1], fx * fy * 1.5f);
}

} // namespace

Widget::Widget(
	QWidget *parent,
	std::function<void(QPainter &, QRect)> background)
: QWidget(parent)
, _background(std::move(background)) {
	setAttribute(Qt::WA_OpaquePaintEvent);
	setAttribute(Qt::WA_TransparentForMouseEvents);
	_timer.setTimerType(Qt::PreciseTimer);
	_timer.setInterval(16);
	_timer.callOnTimeout(this, [this] { step(); });
	hide();
}

void Widget::setPlace(QRect circle, QRect piece) {
	const auto moved = QRectF(circle.translated(-piece.topLeft()));
	if (geometry() == piece && _circle == moved) {
		return;
	}
	_circle = moved;
	_behind = QImage();
	setGeometry(piece);
	update();
}

void Widget::setColor(QColor color, bool animated) {
	if (_to == color) {
		return;
	}
	_from = _to;
	_to = color;
	_wave = animated ? 0. : -1.;
	update();
}

void Widget::setSlow(bool slow) {
	_slow = slow;
	_timer.setInterval(slow ? 33 : 16);
}

void Widget::forget() {
	_behind = QImage();
}

void Widget::paintStill(QPainter &p, QRect circle, double opacity) {
	if (opacity <= 0. || circle.isEmpty()) {
		return;
	}
	if (_last.isNull() || _wave < 0.) {
		if (_circle.isEmpty()) {
			_circle = QRectF(circle);
		}
		if (_last.isNull() || _lastTo != _to) {
			_last = frame(_time, devicePixelRatioF());
			_lastTo = _to;
		}
	}
	const auto scale = circle.width() / _circle.width();
	const auto side = _last.width() / _last.devicePixelRatio() * scale;
	const auto was = p.opacity();
	p.save();
	p.setOpacity(was * opacity);
	p.setRenderHint(QPainter::SmoothPixmapTransform);
	p.drawImage(
		QRectF(
			QRectF(circle).center() - QPointF(side, side) / 2.,
			QSizeF(side, side)),
		_last);
	p.restore();
}

void Widget::showEvent(QShowEvent *e) {
	_clock.start();
	_shown = _time;
	_timer.start();
}

void Widget::hideEvent(QHideEvent *e) {
	_timer.stop();
	_behind = QImage();
}

void Widget::step() {
	const auto passed = std::min(_clock.restart() / 1000., 0.06);
	if (!isActiveWindow()) {
		return;
	}
	_time += passed;
	if (_wave >= 0.) {
		_wave += passed;
		if (_wave > kWave) {
			_wave = -1.;
		}
	}
	// The sand goes slowly, half of the frames is enough after a while.
	const auto quiet = _slow || (_wave < 0. && _time - _shown > 4.);
	const auto interval = quiet ? 33 : 16;
	if (_timer.interval() != interval) {
		_timer.setInterval(interval);
	}
	update();
}

void Widget::follow() {
	const auto passed = _clock.isValid()
		? std::min(_clock.restart() / 1000., 0.06)
		: 0.;
	if (!_clock.isValid()) {
		_clock.start();
	}
	_time += passed;
	if (_wave >= 0.) {
		_wave += passed;
		if (_wave > kWave) {
			_wave = -1.;
		}
	}
	if (!_circle.isEmpty()) {
		_last = frame(_time, devicePixelRatioF());
		_lastTo = _to;
	}
}

QImage Widget::frame(double seconds, double ratio) const {
	const auto radius = float(_circle.width() * ratio / 2.);
	const auto half = radius * (1.07f + kSpread);
	const auto side = int(std::ceil(half * 2.f)) + 2;
	auto result = QImage(side, side, QImage::Format_ARGB32_Premultiplied);
	result.fill(Qt::transparent);
	const auto bits = reinterpret_cast<QRgb*>(result.bits());
	const auto middle = side / 2.f;
	const auto light = [](const QColor &color) {
		return Light{
			float(color.redF()),
			float(color.greenF()),
			float(color.blueF()),
		};
	};
	const auto from = light(_from);
	const auto to = light(_to);
	const auto time = float(seconds);
	const auto wave = float(_wave);
	const auto &grains = Grains();
	const auto count = _slow ? kSlowGrains : kGrains;
	for (auto i = 0; i != count; ++i) {
		const auto &grain = grains[i];
		const auto angle = grain.angle
			+ time * grain.speed
			+ 0.05f * std::sin(time * 0.9f + grain.phase);
		auto distance = radius
			* grain.distance
			* (1.f + 0.02f * std::sin(time * 1.5f + grain.phase));
		auto color = to;
		auto bright = grain.light;
		if (wave >= 0.f) {
			// It starts above the photo and goes clockwise.
			auto turn = (angle + kFull / 4.f) / kFull;
			turn -= std::floor(turn);
			const auto part = (wave - turn * 0.95f - grain.late) / 0.45f;
			const auto done = Ease(part);
			const auto flash = (part > 0.f && part < 1.f)
				? std::sin(part * kFull / 2.f)
				: 0.f;
			const auto mix = [&](float a, float b) {
				const auto value = a + (b - a) * done;
				return value + (1.f - value) * flash * 0.6f;
			};
			color = Light{
				mix(from.r, to.r),
				mix(from.g, to.g),
				mix(from.b, to.b),
			};
			bright = std::min(bright * (1.f + 1.2f * flash), 1.f);
			distance += flash * radius * 0.08f;
		}
		const auto y = std::sin(angle) * distance;
		// The name is right below the photo, the sand fades out above it.
		bright *= std::clamp((1.27f - y / radius) * 6.f, 0.f, 1.f);
		if (bright > 0.02f) {
			Put(
				bits,
				side,
				middle + std::cos(angle) * distance,
				middle + y,
				bright,
				color);
		}
	}
	result.setDevicePixelRatio(ratio);
	return result;
}

void Widget::paintEvent(QPaintEvent *e) {
	const auto ratio = devicePixelRatioF();
	if (_behind.isNull()) {
		_behind = QImage(
			(QSizeF(size()) * ratio).toSize(),
			QImage::Format_RGB32);
		_behind.setDevicePixelRatio(ratio);
		_behind.fill(Qt::black);
		auto q = QPainter(&_behind);
		q.translate(-pos());
		_background(q, geometry());
	}
	auto p = QPainter(this);
	p.drawImage(0, 0, _behind);
	const auto sand = frame(_time, ratio);
	_last = sand;
	_lastTo = _to;
	const auto side = sand.width() / ratio;
	p.drawImage(_circle.center() - QPointF(side, side) / 2., sand);
}

} // namespace SandRing
