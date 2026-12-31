/*
Sandgram: the card of the wallet. By woyd (@alacud).
License: GPL-3.0-or-later with OpenSSL exception, same as Telegram Desktop.
*/
#include "ui/effects/sand_vault.h"

#include <QtCore/QRandomGenerator>
#include <QtGui/QPainter>
#include <QtGui/QPainterPath>
#include <QtGui/QTransform>

#include <algorithm>
#include <cmath>
#include <vector>

namespace SandCard {
namespace {

constexpr auto kPi = 3.14159265358979;
constexpr auto kWide = 936;
constexpr auto kHigh = 570;
constexpr auto kGrains = 4200;

struct Grain {
	double x = 0.; // The place on the card, from its center.
	double y = 0.;
	double fromX = 0.; // The place in the slot, from 0 to 1.
	double fromY = 0.;
	double start = 0.;
	double length = 0.;
	double curve = 0.;
	double turn = 0.;
	double opacity = 0.;
	bool edge = false;
	bool big = false;
};

[[nodiscard]] double Clamp(double value) {
	return std::clamp(value, 0., 1.);
}

[[nodiscard]] double Smooth(double value) {
	value = Clamp(value);
	return value * value * (3. - 2. * value);
}

[[nodiscard]] QColor Mix(const QColor &a, const QColor &b, double part) {
	const auto one = [&](int from, int to) {
		return int(std::lround(from + (to - from) * part));
	};
	return QColor(
		one(a.red(), b.red()),
		one(a.green(), b.green()),
		one(a.blue(), b.blue()));
}

// White grains of the planet, drawn once in a big size.
[[nodiscard]] const QImage &Planet() {
	static const auto Result = [] {
		auto result = QImage(kWide, kHigh, QImage::Format_ARGB32_Premultiplied);
		result.fill(Qt::transparent);
		auto random = QRandomGenerator(7);
		const auto next = [&] { return random.generateDouble(); };
		auto p = QPainter(&result);
		const auto cx = 600.;
		const auto cy = 352.;
		const auto r = 142.;
		const auto cosine = std::cos(0.3);
		const auto sine = std::sin(0.3);
		const auto dot = [&](double x, double y, double opacity, double size) {
			p.setOpacity(opacity);
			p.fillRect(QRectF(
				cx + (x * cosine - y * sine) * r,
				cy + (x * sine + y * cosine) * r,
				size,
				size), Qt::white);
		};
		for (auto i = 0; i != 9500; ++i) {
			const auto angle = next() * 2 * kPi;
			const auto reach = std::sqrt(next());
			const auto x = std::cos(angle) * reach;
			const auto y = std::sin(angle) * reach;
			const auto z = std::sqrt(std::max(1. - reach * reach, 0.));
			const auto light = -0.55 * x - 0.5 * y + 0.55 * z;
			const auto belt = 0.5
				+ 0.5 * std::sin(y * 17 + std::sin(x * 3) * 1.3);
			const auto keep = 0.25 + light * 0.8 * (0.45 + belt * 0.55);
			const auto lucky = next();
			const auto size = (next() < 0.18) ? 3. : 2.1;
			if (light >= 0.02 && lucky <= keep) {
				dot(x, y, std::min(0.3 + light * 0.7, 1.), size);
			}
		}
		for (auto i = 0; i != 9000; ++i) {
			const auto angle = next() * 2 * kPi;
			const auto part = next();
			const auto reach = 1.38 + part * 0.78;
			const auto x = std::cos(angle) * reach;
			const auto y = std::sin(angle) * reach * 0.235;
			const auto opacity = 0.25 + next() * 0.6;
			const auto size = (next() < 0.12) ? 3. : 2.;
			const auto gap = (part > 0.44) && (part < 0.52);
			const auto behind = (y < 0.) && (x * x + y * y < 1.03);
			if (!gap && !behind) {
				dot(x, y, opacity, size);
			}
		}
		return result;
	}();
	return Result;
}

struct Face {
	QImage image;
	QImage planet;
	QSize size;
	double radius = 0.;
	int angle = 0;
	QRgb tint = 0;
};

void Compose(Face &face, const QColor &base) {
	const auto width = double(face.size.width());
	const auto height = double(face.size.height());
	const auto radians = face.angle * kPi / 180.;

	auto foil = QImage(face.size, QImage::Format_ARGB32_Premultiplied);
	{
		const auto pale = Mix(base, Qt::white, 0.62);
		const auto shift = std::sin(radians) * width * 0.9;
		auto light = QLinearGradient(
			QPointF(shift - width, 0.),
			QPointF(shift + 2. * width, height));
		light.setColorAt(0., pale);
		light.setColorAt(0.1, Qt::white);
		light.setColorAt(0.2, Mix(base, QColor(0x8d, 0xf0, 0xff), 0.55));
		light.setColorAt(0.32, pale);
		light.setColorAt(0.43, Mix(base, QColor(0xff, 0xb0, 0xec), 0.55));
		light.setColorAt(0.54, Qt::white);
		light.setColorAt(0.65, Mix(base, QColor(0xff, 0xe6, 0xa3), 0.55));
		light.setColorAt(0.77, pale);
		light.setColorAt(0.89, Mix(base, QColor(0x8d, 0xf0, 0xff), 0.55));
		light.setColorAt(1., Qt::white);
		auto p = QPainter(&foil);
		p.setCompositionMode(QPainter::CompositionMode_Source);
		p.fillRect(foil.rect(), light);
		p.setCompositionMode(QPainter::CompositionMode_DestinationIn);
		p.drawImage(0, 0, face.planet);
	}
	if (face.image.size() != face.size) {
		face.image = QImage(face.size, QImage::Format_ARGB32_Premultiplied);
	}
	face.image.fill(QColor(10, 10, 11));
	auto p = QPainter(&face.image);
	p.drawImage(0, 0, foil);

	// A soft strip of light.
	const auto center = width * (0.5 - 0.75 * std::sin(radians + 0.6));
	const auto half = width * 0.17;
	auto strip = QLinearGradient(
		QPointF(center - half, height * 0.4),
		QPointF(center + half, height * 0.6));
	strip.setColorAt(0., QColor(255, 255, 255, 0));
	strip.setColorAt(0.5, QColor(255, 255, 255, 30));
	strip.setColorAt(1., QColor(255, 255, 255, 0));
	p.fillRect(face.image.rect(), strip);
}

[[nodiscard]] const std::vector<Grain> &Grains(QSize card) {
	static auto Size = QSize();
	static auto Result = std::vector<Grain>();
	if (Size == card) {
		return Result;
	}
	Size = card;
	Result.clear();
	Result.reserve(kGrains);
	auto random = QRandomGenerator(11);
	const auto next = [&] { return random.generateDouble(); };
	const auto width = double(card.width());
	const auto height = double(card.height());
	const auto round = std::min(width, height) * 0.085;
	for (auto i = 0; i != kGrains; ++i) {
		auto x = next() * width;
		auto y = next() * height;
		const auto edge = !(i % 4);
		if (edge) {
			auto way = next() * 2. * (width + height);
			if (way < width) {
				x = way;
				y = 0.;
			} else if ((way -= width) < height) {
				x = width;
				y = way;
			} else if ((way -= height) < width) {
				x = way;
				y = height;
			} else {
				x = 0.;
				y = way - width;
			}
		}
		const auto outside = [&](double value, double size) {
			return (value < round)
				? (value - round)
				: (value > size - round)
				? (value - size + round)
				: 0.;
		};
		const auto ox = outside(x, width);
		const auto oy = outside(y, height);
		const auto reach = std::hypot(ox, oy);
		if (ox && oy && (edge || reach > round)) {
			x += ox * (round / reach - 1.);
			y += oy * (round / reach - 1.);
		}
		x -= width / 2.;
		y -= height / 2.;
		if (edge) {
			const auto away = std::pow(next(), 3) * round * 0.55;
			const auto length = std::max(std::hypot(x, y), 1.);
			x += x / length * away;
			y += y / length * away;
		}
		Result.push_back({
			.x = x,
			.y = y,
			.fromX = 0.08 + next() * 0.84,
			.fromY = 0.3 + next() * 0.6,
			.start = next() * 320.,
			.length = 400. + next() * 230.,
			.curve = (0.15 + next() * 0.4) * width,
			.turn = next() * 2 * kPi,
			.opacity = 0.55 + next() * 0.45,
			.edge = edge,
			.big = (next() < 0.25),
		});
	}
	return Result;
}

} // namespace

void Paint(
		QPainter &p,
		const QRect &card,
		double radius,
		double angle,
		const std::optional<QColor> &tint) {
	if (card.isEmpty()) {
		return;
	}
	static auto Cached = Face();
	const auto ratio = p.device() ? p.device()->devicePixelRatioF() : 1.;
	const auto size = QSize(
		std::max(int(std::lround(card.width() * ratio)), 1),
		std::max(int(std::lround(card.height() * ratio)), 1));
	const auto base = tint.value_or(QColor(0x84, 0x84, 0x96));
	auto degrees = int(std::lround(angle / 3.)) * 3 % 360;
	if (degrees < 0) {
		degrees += 360;
	}
	const auto resized = (Cached.size != size);
	if (resized
		|| Cached.angle != degrees
		|| Cached.tint != base.rgb()
		|| Cached.image.isNull()) {
		if (resized) {
			Cached.size = size;
			Cached.planet = Planet().scaled(
				size,
				Qt::IgnoreAspectRatio,
				Qt::SmoothTransformation);
		}
		Cached.angle = degrees;
		Cached.tint = base.rgb();
		Compose(Cached, base);
	}
	auto brush = QBrush(Cached.image);
	brush.setTransform(QTransform::fromTranslate(
		card.x(),
		card.y()
	).scale(
		card.width() / double(size.width()),
		card.height() / double(size.height())));
	p.save();
	p.setRenderHint(QPainter::Antialiasing);
	p.setPen(Qt::NoPen);
	p.setBrush(brush);
	p.drawRoundedRect(card, radius, radius);
	p.setBrush(Qt::NoBrush);
	p.setPen(QPen(QColor(255, 255, 255, 34), 1.));
	p.drawRoundedRect(
		QRectF(card).adjusted(0.5, 0.5, -0.5, -0.5),
		radius - 0.5,
		radius - 0.5);
	p.restore();
}

void Gather(
		QPainter &p,
		const QRect &slot,
		const QRect &rest,
		const QImage &card,
		int time) {
	if (rest.isEmpty()) {
		return;
	}
	const auto done = Clamp(time / double(kOpenDuration));
	const auto ready = 1. - std::pow(1. - done, 2.3);
	const auto aroundY = -300. * (1. - ready);
	const auto aroundX = 24. * (1. - ready);
	const auto scale = 0.72 + 0.28 * ready;
	const auto center = QRectF(rest).center();

	const auto ratio = p.device() ? p.device()->devicePixelRatioF() : 1.;
	const auto more = rest.height() / 2;
	const auto area = rest.marginsAdded({ more, more, more, more }).united(slot);
	static auto Layer = QImage();
	const auto size = QSize(
		int(std::ceil(area.width() * ratio)),
		int(std::ceil(area.height() * ratio)));
	if (Layer.size() != size) {
		Layer = QImage(size, QImage::Format_ARGB32_Premultiplied);
	}
	Layer.fill(Qt::transparent);
	const auto line = Layer.bytesPerLine() / int(sizeof(QRgb));
	const auto bits = reinterpret_cast<QRgb*>(Layer.bits());
	const auto put = [&](double x, double y, double opacity, bool big) {
		const auto left = int((x - area.x()) * ratio);
		const auto top = int((y - area.y()) * ratio);
		const auto side = std::max(int(ratio * (big ? 2. : 1.4)), 1);
		const auto value = int(Clamp(opacity) * 255);
		if (value < 5
			|| left < 0
			|| top < 0
			|| left + side > size.width()
			|| top + side > size.height()) {
			return;
		}
		const auto color = qRgba(value, value, value, value);
		for (auto row = top; row != top + side; ++row) {
			for (auto column = left; column != left + side; ++column) {
				auto &pixel = bits[row * line + column];
				if (qAlpha(pixel) < value) {
					pixel = color;
				}
			}
		}
	};
	const auto cosY = std::cos(aroundY * kPi / 180.);
	const auto sinY = std::sin(aroundY * kPi / 180.);
	const auto cosX = std::cos(aroundX * kPi / 180.);
	const auto sinX = std::sin(aroundX * kPi / 180.);
	const auto deep = 1024.;
	for (const auto &grain : Grains(rest.size())) {
		const auto part = (time - grain.start) / grain.length;
		if (part <= 0.) {
			continue;
		}
		const auto x3 = grain.x * scale * cosY;
		const auto z3 = -grain.x * scale * sinY;
		const auto y3 = grain.y * scale * cosX - z3 * sinX;
		const auto depth = grain.y * scale * sinX + z3 * cosX;
		const auto wide = deep / (deep - depth);
		auto x = center.x() + x3 * wide;
		auto y = center.y() + y3 * wide;
		auto opacity = grain.opacity
			* (0.55 + 0.45 * std::clamp(depth / (rest.width() / 3.), -1., 1.));
		if (part < 1.) {
			const auto eased = Smooth(part);
			const auto side = std::sin(part * kPi) * grain.curve;
			const auto turn = grain.turn * 0.35 + part * 5.;
			const auto fromX = slot.x() + slot.width() * grain.fromX;
			const auto fromY = slot.y() + slot.height() * grain.fromY;
			x = fromX + (x - fromX) * eased + std::cos(turn) * side;
			y = fromY + (y - fromY) * eased + std::sin(turn) * side * 0.7;
			opacity *= std::min(part * 7., 1.);
		} else if (!grain.edge) {
			opacity *= Clamp(1. - (time - 1080) / 260.);
		}
		if (grain.edge) {
			const auto fall = Clamp((time - 1140) / 360.);
			x += std::cos(grain.turn) * fall * 12.;
			y += fall * fall * 34.;
			opacity *= 1. - fall;
		}
		put(x, y, opacity, grain.big);
	}
	p.save();
	Layer.setDevicePixelRatio(1.);
	p.drawImage(QRectF(
		area.x(),
		area.y(),
		size.width() / ratio,
		size.height() / ratio), Layer);
	const auto shown = Smooth((time - 940) / 330.);
	if (shown > 0. && !card.isNull()) {
		p.setOpacity(shown);
		p.setRenderHint(QPainter::Antialiasing);
		p.setRenderHint(QPainter::SmoothPixmapTransform);
		auto turn = QTransform();
		turn.translate(center.x(), center.y());
		turn.rotate(aroundX, Qt::XAxis);
		turn.rotate(aroundY, Qt::YAxis);
		turn.scale(scale, scale);
		p.setTransform(turn, true);
		p.drawImage(QRectF(
			-rest.width() / 2.,
			-rest.height() / 2.,
			rest.width(),
			rest.height()), card, QRectF(QPointF(), QSizeF(card.size())));
	}
	p.restore();
}

double Around(int time) {
	return Smooth((time - 1050) / 330.);
}

void PaintIcon(QPainter &p, const QRectF &area, const QColor &color) {
	p.save();
	p.setRenderHint(QPainter::Antialiasing);
	p.translate(area.topLeft());
	p.scale(area.width() / 24., area.height() / 24.);
	p.setPen(QPen(color, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
	p.setBrush(Qt::NoBrush);
	auto path = QPainterPath();
	path.moveTo(18.5, 8.);
	path.lineTo(18.5, 6.5);
	path.arcTo(QRectF(14.5, 4.5, 4., 4.), 0., 90.);
	path.lineTo(6., 4.5);
	path.arcTo(QRectF(3.5, 4.5, 5., 5.), 90., 180.);
	path.lineTo(18.5, 9.5);
	path.arcTo(QRectF(16.5, 9.5, 4., 4.), 90., -90.);
	path.lineTo(20.5, 17.);
	path.arcTo(QRectF(15.5, 14.5, 5., 5.), 0., -90.);
	path.lineTo(6., 19.5);
	path.arcTo(QRectF(3.5, 14.5, 5., 5.), 270., -90.);
	path.lineTo(3.5, 7.);
	p.drawPath(path);
	p.setPen(Qt::NoPen);
	p.setBrush(color);
	p.drawEllipse(QPointF(16.5, 14.5), 1.2, 1.2);
	p.restore();
}

} // namespace SandCard
