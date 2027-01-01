/*
Sandgram: sand effects for a fork of Telegram Desktop.
License: GPL-3.0-or-later with OpenSSL exception, same as Telegram Desktop.
*/
#include "ui/effects/sand.h"
#include "ui/effects/sand_over.h"

#ifndef SAND_TEST
#include "core/application.h"
#include "lang/lang_keys.h"
#include "ui/abstract_button.h"
#include "ui/power_saving.h"
#include "ui/style/style_core_scale.h"
#include "styles/palette.h"
#else
#include <QtWidgets/QAbstractButton>
#endif

#include <QtCore/QCoreApplication>
#include <QtCore/QDate>
#include <QtCore/QEvent>
#include <QtCore/QLocale>
#include <QtCore/QElapsedTimer>
#include <QtCore/QPointer>
#include <QtCore/QRandomGenerator>
#include <QtCore/QSettings>
#include <QtCore/QThread>
#include <QtCore/QTimer>
#include <QtGui/QImage>
#include <QtGui/QKeyEvent>
#include <QtGui/QMouseEvent>
#include <QtGui/QPainter>
#include <QtGui/QPainterPath>
#include <QtGui/QLinearGradient>
#include <QtGui/QPaintEvent>
#include <QtGui/QRegion>
#include <QtGui/QWheelEvent>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QPlainTextEdit>
#include <QtWidgets/QTextEdit>
#include <QtWidgets/QWidget>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <tuple>
#include <utility>
#include <vector>

namespace Ui::Sand {
namespace {

constexpr auto kForms = 8;
constexpr auto kGrains = 14000;
constexpr auto kMorphMs = 1300;
constexpr auto kWaveMs = 1500;
constexpr auto kBurstMs = 620;
constexpr auto kFrameMs = 16;
constexpr auto kTwoPi = 6.28318530718f;
constexpr auto kTreeScale = 0.7f;
constexpr auto kTreeShift = 0.1f;

struct Grain {
	float x = 0.f;
	float y = 0.f;
	float light = 0.f;
};

[[nodiscard]] bool Enabled() {
#ifndef SAND_TEST
	return !PowerSaving::On(PowerSaving::kChatEffects)
		&& !PowerSaving::On(PowerSaving::kAnimations);
#else
	return true;
#endif
}

bool &WeakState() {
	// Until it is chosen, a processor with up to four threads is weak.
	static auto Value = QSettings(
		QStringLiteral("woyd"),
		QStringLiteral("Sandgram")
	).value(
		QStringLiteral("weak"),
		(QThread::idealThreadCount() <= 4)).toBool();
	return Value;
}

QElapsedTimer &ScrollClock() {
	static auto Value = QElapsedTimer();
	return Value;
}

// The picture takes too long again and again, so there will be less sand.
void Spent(qint64 milliseconds) {
	static auto Slow = 0;
	Slow = (milliseconds > 14) ? (Slow + 1) : std::max(Slow - 1, 0);
	if (Slow > 12) {
		Slow = 0;
		WeakState() = true;
	}
}

[[nodiscard]] int Frame() {
	return WeakState() ? 33 : 16;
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

[[nodiscard]] QColor WithAlpha(QColor color, double alpha) {
	color.setAlphaF(std::clamp(alpha, 0., 1.));
	return color;
}

// Every form is built from the same random stream, so a grain keeps its
// identity when one form flows into another.
[[nodiscard]] std::vector<Grain> BuildForm(
		int form,
		float spin = 0.f,
		int count = kGrains) {
	auto random = QRandomGenerator(quint32(977 + form));
	const auto r = [&] { return float(random.generateDouble()); };
	const auto spread = [&] { return (r() + r() + r() - 1.5f) / 1.5f; };
	auto result = std::vector<Grain>(count);
	for (auto &grain : result) {
		const auto turned = (form == 0) || (form == 7);
		const auto a = r() * kTwoPi + (turned ? spin : 0.f);
		const auto k = r();
		auto x = 0.f, y = 0.f, z = 0.f;
		auto flat = false;
		auto hidden = false;
		auto shine = 0.f;
		auto tilt = 0.42f;
		switch (form) {
		case 0: { // Black hole.
			flat = true;
			if (k < 0.55f) {
				const auto q = 0.56f + std::pow(r(), 1.9f) * 1.15f;
				x = std::cos(a) * q;
				y = std::sin(a) * q * 0.13f + spread() * 0.02f;
				hidden = (std::sin(a) < 0.f) && (std::hypot(x, y) < 0.41f);
			} else if (k < 0.7f) {
				const auto q = 0.4f + spread() * 0.008f;
				x = std::cos(a) * q;
				y = std::sin(a) * q;
			} else {
				const auto q = 0.46f + std::pow(r(), 2.2f) * 0.62f;
				x = std::cos(a) * q * 1.06f;
				y = std::sin(a) * q;
			}
		} break;
		case 1: { // Galaxy.
			const auto q = std::pow(r(), 0.7f) * 1.5f;
			const auto t = (k < 0.5f ? 0.f : 3.14159f)
				+ q * 3.1f
				+ spread() * 0.5f / (0.4f + q);
			x = std::cos(t) * q;
			z = std::sin(t) * q;
			y = spread() * 0.1f;
		} break;
		case 2: { // Planet.
			if (k < 0.55f) {
				const auto h = std::round((r() * 2.f - 1.f) * 15.f) / 15.f;
				const auto q = std::sqrt(std::max(0.f, 1.f - h * h)) * 0.62f;
				x = std::cos(a) * q;
				y = h * 0.62f;
				z = std::sin(a) * q;
			} else {
				const auto q = 0.9f + std::floor(r() * 5.f) * 0.12f + spread() * 0.02f;
				x = std::cos(a) * q;
				z = std::sin(a) * q;
			}
		} break;
		case 3: { // Flower.
			const auto layer = std::ceil(r() * 6.f) / 6.f;
			const auto petal = std::abs(std::cos(a * 2.5f));
			const auto q = (0.3f + petal * 0.95f) * layer;
			x = std::cos(a) * q;
			z = std::sin(a) * q;
			y = 0.12f - petal * 0.3f * layer;
			tilt = 0.8f;
		} break;
		case 4: { // Torus.
			const auto u = std::floor(k * 48.f) / 48.f * kTwoPi;
			const auto c = 0.95f + std::cos(a) * 0.4f;
			x = std::cos(u) * c;
			y = std::sin(a) * 0.4f;
			z = std::sin(u) * c;
		} break;
		case 5: { // Funnel.
			const auto q = 0.08f + std::pow(r(), 0.8f) * 1.3f;
			const auto t = std::floor(k * 6.f) / 6.f * kTwoPi
				+ std::log(q) * 2.2f
				+ spread() * 0.18f;
			x = std::cos(t) * q;
			z = std::sin(t) * q;
			y = 0.34f / (q + 0.28f) - 0.55f;
		} break;
		case 6: { // Knot.
			const auto c = std::cos(3.f * a) * 0.4f + 0.82f;
			const auto b = k * kTwoPi;
			x = std::cos(2.f * a) * c + std::cos(b) * 0.1f;
			y = std::sin(3.f * a) * 0.4f + std::sin(b) * 0.1f;
			z = std::sin(2.f * a) * c + std::cos(b + 1.f) * 0.1f;
		} break;
		case 7: { // Eclipse.
			flat = true;
			const auto ray = 0.3f
				+ 0.7f * std::abs(std::sin(a * 5.f + std::sin(a * 3.f)));
			const auto q = (k < 0.4f)
				? (0.78f + spread() * 0.007f)
				: (0.79f + std::pow(r(), 2.6f) * 0.8f * ray);
			x = std::cos(a) * q;
			y = std::sin(a) * q;
		} break;
		case kTreeForm: {
			const auto lamp = (k < 0.1f), star = (k > 0.97f);
			const auto trunk = (k > 0.95f) && !star;
			const auto t = lamp ? (0.05f + k * 9.5f) : std::pow(r(), 0.62f);
			const auto step = std::fmod(t * 4.f, 1.f);
			const auto wide = 0.05f + 0.72f * t;
			const auto q = lamp
				? (wide * 0.86f)
				: (wide * (0.62f + 0.38f * step)
					* (0.5f + 0.5f * std::sqrt(r())));
			const auto turn = lamp ? (t * kTwoPi * 4.6f + spin) : a;
			tilt = 0.17f;
			if (star) {
				const auto ray = std::pow(std::abs(std::cos(a * 2.5f)), 3.f);
				const auto s = r() * 0.17f * (0.3f + 0.7f * ray);
				x = std::cos(a + 0.314f) * s;
				y = -1.02f + std::sin(a + 0.314f) * s;
			} else if (trunk) {
				x = spread() * 0.06f;
				y = 0.78f + r() * 0.16f;
			} else {
				x = std::cos(turn) * q;
				z = std::sin(turn) * q;
				y = -0.95f + 1.7f * t;
				hidden = lamp && (z < -0.02f);
			}
			// Below the header of a chat.
			x *= kTreeScale;
			y = y * kTreeScale + kTreeShift;
			z *= kTreeScale;
			shine = (lamp || star) ? 1.f : (z > 0.f) ? 0.f : -0.18f;
		} break;
		}
		auto depth = 1.f;
		if (!flat) {
			if (spin != 0.f && form != kTreeForm) {
				const auto c = std::cos(spin), s = std::sin(spin);
				const auto nx = x * c - z * s;
				z = x * s + z * c;
				x = nx;
			}
			const auto c = std::cos(tilt), s = std::sin(tilt);
			const auto ny = y * c + z * s;
			const auto nz = z * c - y * s;
			depth = 3.4f / (3.4f - nz);
			x *= depth;
			y = ny * depth;
		}
		const auto lean = (form == kTreeForm) ? 0.f : 0.16f;
		const auto c = std::cos(lean), s = std::sin(lean);
		grain.x = x * c - y * s;
		grain.y = x * s + y * c;
		grain.light = hidden
			? 0.f
			: std::max(
				(0.22f + 0.5f * r()) * std::clamp(depth, 0.6f, 1.25f) + shine,
				0.04f);
	}
	return result;
}

std::map<int, std::vector<Grain>> &Forms() {
	static auto Result = std::map<int, std::vector<Grain>>();
	return Result;
}

// The own form: a word or a picture, bright places get more sand.
[[nodiscard]] std::vector<Grain> BuildOwn() {
	const auto settings = QSettings(
		QStringLiteral("woyd"),
		QStringLiteral("Sandgram"));
	const auto word = settings.value(QStringLiteral("ownWord")).toString();
	const auto path = settings.value(QStringLiteral("ownPicture")).toString();
	auto image = QImage();
	if (!path.isEmpty()) {
		image = QImage(path);
	}
	if (image.isNull()) {
		image = QImage(600, 240, QImage::Format_RGB32);
		image.fill(Qt::black);
		auto p = QPainter(&image);
		auto font = QFont();
		font.setBold(true);
		font.setPixelSize(200);
		const auto text = word.isEmpty() ? QStringLiteral("Sandgram") : word;
		const auto width = std::max(
			QFontMetrics(font).horizontalAdvance(text),
			1);
		font.setPixelSize(std::clamp(200 * 560 / width, 24, 200));
		p.setFont(font);
		p.setPen(Qt::white);
		p.drawText(image.rect(), Qt::AlignCenter, text);
	}
	image = image.scaled(
		360,
		360,
		Qt::KeepAspectRatio,
		Qt::SmoothTransformation
	).convertToFormat(QImage::Format_ARGB32);
	const auto w = image.width(), h = image.height();
	auto sums = std::vector<float>(w * h);
	auto sum = 0.f;
	for (auto y = 0; y != h; ++y) {
		const auto line = reinterpret_cast<const QRgb*>(image.constScanLine(y));
		for (auto x = 0; x != w; ++x) {
			const auto light = qGray(line[x]) * qAlpha(line[x]) / 65025.f;
			sum += (light > 0.08f) ? (light * light) : 0.f;
			sums[y * w + x] = sum;
		}
	}
	auto result = std::vector<Grain>(kGrains);
	if (sum <= 0.f) {
		return result;
	}
	auto random = QRandomGenerator(4242);
	const auto scale = 2.1f / std::max(w, h);
	for (auto &grain : result) {
		const auto find = float(random.generateDouble()) * sum;
		const auto i = std::min(
			int(std::lower_bound(begin(sums), end(sums), find) - begin(sums)),
			w * h - 1);
		const auto fx = float(random.generateDouble());
		const auto fy = float(random.generateDouble());
		grain.x = (i % w + fx - w / 2.f) * scale;
		grain.y = (i / w + fy - h / 2.f) * scale;
		grain.light = 0.3f + 0.5f * float(random.generateDouble());
	}
	return result;
}

[[nodiscard]] const std::vector<Grain> &Form(int form) {
	auto &Forms = Sand::Forms();
	const auto i = Forms.find(form);
	return (i != end(Forms))
		? i->second
		: Forms.emplace(
			form,
			(form == kOwnForm) ? BuildOwn() : BuildForm(form)).first->second;
}

void AddLight(uchar *pixel, int value) {
	for (auto i = 0; i != 3; ++i) {
		pixel[i] = uchar(std::min(255, int(pixel[i]) + value));
	}
}

// Four neighbour pixels share the light, so grains stay smooth in motion.
void PutGrain(QImage &to, float x, float y, float light) {
	const auto left = int(std::floor(x)), top = int(std::floor(y));
	if (left < 0
		|| top < 0
		|| left + 1 >= to.width()
		|| top + 1 >= to.height()) {
		return;
	}
	const auto fx = x - left, fy = y - top;
	const auto full = light * 255.f;
	const auto line = to.scanLine(top) + left * 4;
	const auto next = line + to.bytesPerLine();
	AddLight(line, int(full * (1.f - fx) * (1.f - fy)));
	AddLight(line + 4, int(full * fx * (1.f - fy)));
	AddLight(next, int(full * (1.f - fx) * fy));
	AddLight(next + 4, int(full * fx * fy));
}

struct Scene {
	QPointer<QWidget> widget;
	QImage cache;
	QSize size;
	QElapsedTimer morph;
	QElapsedTimer wave;
	QPointF pointer;
	float scrollOffset = 0.f;
	quint64 chat = 0;
	QRgb colors = 0;
	int from = 0;
	int to = 0;
	bool hasPointer = false;
	bool started = false;
	bool dirty = true;
	bool scheduled = false;
	bool touching = false;
	QRect touched;
	qint64 painted = 0;
	int interval = kFrameMs;
	float reach = 0.f;
};

[[nodiscard]] QRect Around(const Scene &scene, QPointF point) {
	const auto reach = int(scene.reach > 0.f ? scene.reach : 160.f);
	return QRect(point.toPoint() - QPoint(reach, reach), QSize(reach, reach) * 2);
}

[[nodiscard]] std::vector<std::unique_ptr<Scene>> &Scenes() {
	static auto Result = std::vector<std::unique_ptr<Scene>>();
	return Result;
}

[[nodiscard]] Scene &SceneFor(QWidget *widget) {
	auto &list = Scenes();
	list.erase(
		std::remove_if(begin(list), end(list), [](const auto &scene) {
			return !scene->widget;
		}),
		end(list));
	for (const auto &scene : list) {
		if (scene->widget == widget) {
			return *scene;
		}
	}
	list.push_back(std::make_unique<Scene>());
	list.back()->widget = widget;
	return *list.back();
}

[[nodiscard]] float Progress(const QElapsedTimer &timer, int duration) {
	return timer.isValid()
		? std::min(float(timer.elapsed()) / duration, 1.f)
		: 1.f;
}

[[nodiscard]] qint64 Clock() {
	static const auto Timer = [] {
		auto result = QElapsedTimer();
		result.start();
		return result;
	}();
	return Timer.elapsed();
}

void Render(Scene &scene, QSize size, qreal ratio) {
	const auto pixels = QSize(
		int(std::ceil(size.width() * ratio)),
		int(std::ceil(size.height() * ratio)));
	if (scene.cache.size() != pixels) {
		scene.cache = QImage(pixels, QImage::Format_RGB32);
	}
	scene.cache.setDevicePixelRatio(1.);
	scene.cache.fill(Qt::black);

	const auto morph = Progress(scene.morph, kMorphMs);
	const auto wave = Progress(scene.wave, kWaveMs);
	const auto &a = Form(scene.from);
	const auto &b = Form(scene.to);
	const auto w = float(pixels.width()), h = float(pixels.height());
	const auto large = size.height() > 300;
	const auto scale = large
		? std::min(w * 0.52f, h * 0.48f)
		: std::min(w, h) * 0.38f;
	const auto weak = WeakState();
	const auto dim = (large ? 1.35f : 0.9f) * (weak ? 1.7f : 1.f);
	const auto soft = [](float from, float till, float value) {
		const auto t = std::clamp((value - from) / (till - from), 0.f, 1.f);
		return t * t * (3.f - 2.f * t);
	};
	// The sand starts below the header and hides near the messages field.
	const auto shade = [&](float x, float y) {
		return soft(0.04f, 0.2f, y)
			* (1.f - 0.6f * soft(0.4f, 0.75f, y))
			* (1.f - soft(0.75f, 0.97f, y))
			* soft(0.f, 0.12f, x);
	};
	const auto dense = ratio >= 1.4;
	const auto front = wave * 2.4f;
	const auto force = (wave < 1.f) ? (1.f - wave) * 0.09f : 0.f;
	const auto interactive = Enabled() && InteractiveSand() && !weak;
	const auto usePointer = interactive && scene.hasPointer;
	const auto pxMouse = float(scene.pointer.x() * ratio);
	const auto pyMouse = float(scene.pointer.y() * ratio);
	const auto mouseRadius = std::clamp(
		std::min(w, h) * 0.22f,
		72.f * float(ratio),
		130.f * float(ratio));
	scene.reach = mouseRadius / float(ratio) + 34.f;
	const auto scrollShift = interactive ? scene.scrollOffset : 0.f;
	for (auto i = 0; i < kGrains; i += (weak ? 3 : 1)) {
		const auto seed = float((i * 7919) % kGrains) / kGrains;
		const auto t = std::clamp(morph * 1.5f - seed * 0.5f, 0.f, 1.f);
		const auto e = t * t * (3.f - 2.f * t);
		auto x = a[i].x + (b[i].x - a[i].x) * e;
		auto y = a[i].y + (b[i].y - a[i].y) * e;
		if (t > 0.f && t < 1.f) {
			const auto mid = std::sin(3.14159f * e);
			const auto turn = mid * (1.f + seed);
			const auto c = std::cos(turn), s = std::sin(turn);
			const auto nx = x * c - y * s;
			y = (x * s + y * c) * (1.f + mid * (seed - 0.4f) * 0.6f);
			x = nx * (1.f + mid * (seed - 0.4f) * 0.6f);
		}
		auto light = a[i].light + (b[i].light - a[i].light) * e;
		if (light <= 0.f) {
			continue;
		}
		if (scrollShift != 0.f) {
			y += scrollShift * (0.4f + seed * 0.6f);
		}
		if (force > 0.f) {
			const auto px = x, py = y - 1.1f;
			const auto distance = std::hypot(px, py) + 0.001f;
			const auto delta = (distance - front) / 0.22f;
			const auto push = std::exp(-delta * delta);
			x += px / distance * push * force;
			y += py / distance * push * force;
			light *= 1.f + push * (1.f - wave) * 1.5f;
		}
		auto drawX = w / 2.f + x * scale;
		auto drawY = h * (large ? 0.47f : 0.5f) + y * scale;
		if (usePointer) {
			const auto dx = drawX - pxMouse;
			const auto dy = drawY - pyMouse;
			const auto squared = dx * dx + dy * dy;
			if (squared > 0.25f && squared < mouseRadius * mouseRadius) {
				const auto dist = std::sqrt(squared);
				const auto k = 1.f - dist / mouseRadius;
				const auto push = k * k * 28.f * float(ratio);
				drawX += (dx / dist) * push;
				drawY += (dy / dist) * push;
				light *= 1.f + k * 0.85f;
			}
		}
		const auto shine = std::min(light * dim, 1.f)
			* (large ? shade(drawX / w, drawY / h) : 1.f);
		if (shine < 0.004f) {
			continue;
		}
		PutGrain(scene.cache, drawX, drawY, shine);
		if (large && (dense || i % 6 == 0)) {
			// Some grains are bigger, so the sand has a depth.
			PutGrain(scene.cache, drawX + 1.f, drawY, shine * 0.8f);
			PutGrain(scene.cache, drawX, drawY + 1.f, shine * 0.8f);
			if (dense && i % 6 == 0) {
				PutGrain(scene.cache, drawX + 1.f, drawY + 1.f, shine);
				PutGrain(scene.cache, drawX - 1.f, drawY, shine * 0.7f);
			}
		}
	}
	if (scrollShift != 0.f) {
		scene.scrollOffset *= 0.86f;
	}
	if (!interactive || std::abs(scene.scrollOffset) <= 0.003f) {
		scene.scrollOffset = 0.f;
	}
	scene.cache.setDevicePixelRatio(ratio);
	scene.size = size;
}

int &WinterState() {
	static auto Value = std::clamp(QSettings(
		QStringLiteral("woyd"),
		QStringLiteral("Sandgram")
	).value(QStringLiteral("winter"), 0).toInt(), 0, 3);
	return Value;
}

// A snowflake with six arms, or a soft ball when it is far away.
void PaintFlake(
		QPainter &p,
		QPointF center,
		double size,
		double turn,
		const QColor &color) {
	if (size < 3.2) {
		p.setPen(Qt::NoPen);
		p.setBrush(color);
		p.drawEllipse(center, size / 2., size / 2.);
		return;
	}
	auto pen = QPen(color);
	pen.setWidthF(std::max(size / 9., 0.8));
	pen.setCapStyle(Qt::RoundCap);
	p.setPen(pen);
	const auto radius = size / 2.;
	const auto at = [&](double angle, double away) {
		return center + QPointF(std::cos(angle), std::sin(angle)) * away;
	};
	for (auto i = 0; i != 6; ++i) {
		const auto angle = turn + i * kTwoPi / 6.;
		const auto from = at(angle, radius * 0.55);
		p.drawLine(center, at(angle, radius));
		for (const auto side : { -0.62, 0.62 }) {
			p.drawLine(from, from + QPointF(
				std::cos(angle + side),
				std::sin(angle + side)) * radius * 0.38);
		}
	}
}

[[nodiscard]] QColor FlakeColor() {
	return (Bg().lightness() > 128) ? QColor(126, 146, 178) : Fg();
}

// The air of the whole window. Every flake has its own depth, speed and
// way, the wind is common, and the mouse moves them aside. Nothing in the
// window depends on it, it never takes the mouse.
class Air final : public QWidget {
public:
	explicit Air(QWidget *parent);

	static void Ensure(QWidget *inside);

protected:
	bool eventFilter(QObject *object, QEvent *e) override;
	void paintEvent(QPaintEvent *e) override;

private:
	struct Flake {
		QPointF place;
		double depth = 0.; // 0 is far away, 1 is near.
		double phase = 0.;
		double turn = 0.;
		double spin = 0.;
		QPointF push;
		double seen = 1.;
	};

	void step();
	void paint(QPainter &p, const QRegion &clip);
	void add(bool anywhere);
	[[nodiscard]] static double Size(const Flake &flake) {
		return 1.6 + flake.depth * flake.depth * flake.depth * 9.;
	}
	[[nodiscard]] static QRect Rect(const Flake &flake) {
		const auto half = Size(flake) / 2. + 1.5;
		return QRectF(
			flake.place - QPointF(half, half),
			QSizeF(half, half) * 2.).toAlignedRect();
	}

	SandOver::Layer _layer{ this };
	std::vector<Flake> _flakes;
	QTimer _timer;
	QElapsedTimer _clock;
	qint64 _last = 0;
	double _shown = 0.;
	double _cost = 0.;
	int _heavy = 0;
	bool _covered = false;

};

Air::Air(QWidget *parent) : QWidget(parent) {
	setAttribute(Qt::WA_TransparentForMouseEvents);
	setAttribute(Qt::WA_NoSystemBackground);
	setFocusPolicy(Qt::NoFocus);
	setGeometry(parent->rect());
	parent->installEventFilter(this);
	_clock.start();
	// Slow flakes move by less than two points between these frames, but
	// each frame sends the window to the screen, that is the whole price.
	_timer.setInterval(WeakState() ? 50 : 33);
	_timer.callOnTimeout(this, [this] { step(); });
	_timer.start();
	show();
}

void Air::Ensure(QWidget *inside) {
	if (!WinterState() || !Enabled()) {
		return;
	}
	const auto window = inside->window();
	auto body = inside;
	while (body->parentWidget() && body->parentWidget() != window) {
		body = body->parentWidget();
	}
	if (body == window || body == inside) {
		return;
	}
	static auto Shown = std::vector<QPointer<Air>>();
	for (const auto &air : Shown) {
		if (air && air->parentWidget() == body) {
			return;
		}
	}
	// Not from the inside of the painting.
	QTimer::singleShot(0, body, [=] {
		for (const auto &air : Shown) {
			if (air && air->parentWidget() == body) {
				return;
			}
		}
		Shown.erase(
			std::remove_if(begin(Shown), end(Shown), [](const auto &air) {
				return !air;
			}),
			end(Shown));
		Shown.push_back(new Air(body));
	});
}

bool Air::eventFilter(QObject *object, QEvent *e) {
	if (object == parentWidget() && e->type() == QEvent::Resize) {
		setGeometry(parentWidget()->rect());
	}
	return QWidget::eventFilter(object, e);
}

void Air::add(bool anywhere) {
	auto &random = *QRandomGenerator::global();
	const auto r = [&] { return random.generateDouble(); };
	_flakes.push_back({
		.place = QPointF(
			r() * (width() + 80) - 40,
			anywhere ? (r() * height()) : (-12. - r() * 60.)),
		.depth = r(),
		.phase = r() * kTwoPi,
		.turn = r() * kTwoPi,
		.spin = (r() - 0.5) * 1.6,
	});
}

void Air::step() {
	const auto now = _clock.elapsed();
	const auto passed = std::min(int(now - _last), 120) / 1000.;
	_last = now;
	if (!window()->isActiveWindow() || !isVisible()) {
		return;
	}
	if (SandOver::Covered(this)) {
		// No snow over the settings, the player and other cards.
		if (!_covered) {
			_covered = true;
			_flakes.clear();
			update();
		}
		return;
	} else if (_covered) {
		_covered = false;
		_shown = 0.;
	}
	const auto above = SandOver::Above(this);
	if (above.contains(rect())
		&& QRegion(rect()).subtracted(above).isEmpty()) {
		// A box is opened above, the snow waits below it.
		return;
	}
	const auto level = WinterState();
	const auto wanted = (!Enabled() || _heavy >= 40)
		? 0
		: std::array{ 0, 34, 70, 130 }[level] / (WeakState() ? 2 : 1);
	const auto area = width() * height() / 700000.;
	const auto count = int(wanted * std::clamp(area, 0.5, 1.8));
	_shown += ((count ? 1. : 0.) - _shown) * std::min(passed * 1.6, 1.);
	if (!count && _shown < 0.02) {
		if (_heavy >= 40) {
			// Too heavy for this computer, no snow till the next start.
			_flakes.clear();
			_timer.stop();
			hide();
			return;
		}
		close();
		deleteLater();
		return;
	}
	while (int(_flakes.size()) < count) {
		add(_flakes.empty() || _shown < 0.3);
	}
	if (count && int(_flakes.size()) > count) {
		_flakes.resize(count);
	}
	const auto t = now / 1000.;
	const auto wind = 16. * std::sin(t * 0.13)
		+ 9. * std::sin(t * 0.37 + 1.)
		+ 5. * std::sin(t * 0.91 + 4.);
	const auto mouse = QPointF(mapFromGlobal(QCursor::pos()));
	auto region = QRegion();
	auto places = std::vector<QRect>();
	places.reserve(_flakes.size());
	for (auto &flake : _flakes) {
		if (flake.seen > 0.) {
			region += Rect(flake);
		}
		const auto close1 = 0.35 + flake.depth * 0.9;
		const auto away = flake.place - mouse;
		const auto length = std::hypot(away.x(), away.y());
		if (length < 64. && length > 0.5) {
			flake.push += away / length * (64. - length) * 9. * passed;
		}
		flake.push *= std::exp(-passed * 2.2);
		flake.turn += flake.spin * passed;
		flake.place += QPointF(
			(wind + 13. * std::sin(t * 0.8 + flake.phase)) * close1,
			22. + 34. * flake.depth
				+ 7. * std::sin(t * 1.3 + flake.phase * 2.)) * passed
			+ flake.push * passed * 6.;
		if (flake.place.y() > height() + 10.) {
			flake.place = QPointF(
				QRandomGenerator::global()->generateDouble() * width(),
				-10.);
		} else if (flake.place.x() < -50.) {
			flake.place.setX(width() + 40.);
		} else if (flake.place.x() > width() + 50.) {
			flake.place.setX(-40.);
		}
		// It melts before a menu, a lamp or anything else that is above.
		const auto place = Rect(flake);
		if (above.intersects(place)) {
			flake.seen = 0.;
		} else {
			const auto near1 = above.intersects(
				place.marginsAdded({ 14, 14, 14, 14 }));
			flake.seen = std::clamp(
				flake.seen + (near1 ? -4. : 4.) * passed,
				0.,
				1.);
		}
		if (flake.seen > 0.) {
			places.push_back(place);
			region += place;
		}
	}
	const auto fast = _layer.frame(std::move(places), [&](QPainter &p) {
		paint(p, QRegion());
	});
	const auto least = WeakState() ? 50 : 33;
	if (fast) {
		if (_timer.interval() != least) {
			_timer.setInterval(least);
		}
		return;
	}
	// The usual way: the chat below is painted together with the snow, so
	// the whole price is measured, it is a tenth of one core at most.
	auto clock = QElapsedTimer();
	clock.start();
	repaint(region);
	const auto spent = clock.nsecsElapsed() / 1000000.;
	_cost += (spent - _cost) * 0.1;
	_timer.setInterval(std::clamp(int(std::lround(_cost * 10.)), 33, 100));
	_heavy = std::clamp(_heavy + ((_cost > 12.) ? 1 : -1), 0, 40);
}

void Air::paint(QPainter &p, const QRegion &clip) {
	p.setRenderHint(QPainter::Antialiasing);
	const auto color = FlakeColor();
	for (const auto &flake : _flakes) {
		if (flake.seen > 0.
			&& (clip.isEmpty() || clip.intersects(Rect(flake)))) {
			const auto alpha = (0.28 + 0.5 * flake.depth) * _shown;
			PaintFlake(
				p,
				flake.place,
				Size(flake),
				flake.turn,
				WithAlpha(color, alpha * flake.seen));
		}
	}
}

void Air::paintEvent(QPaintEvent *e) {
	auto p = QPainter(this);
	auto places = std::vector<QRect>();
	places.reserve(_flakes.size());
	for (const auto &flake : _flakes) {
		if (flake.seen > 0.) {
			places.push_back(Rect(flake));
		}
	}
	_layer.painted(p, e->region(), std::move(places));
	paint(p, e->region());
}

class Burst final : public QWidget {
public:
	Burst(QWidget *window, QRect target, bool round);

protected:
	void paintEvent(QPaintEvent *e) override;

private:
	struct Piece {
		QPointF from;
		QPointF to;
		float light = 0.f;
		float size = 1.f;
	};
	std::vector<Piece> _pieces;
	QElapsedTimer _time;
	QTimer _timer;

};

Burst::Burst(QWidget *window, QRect target, bool round) : QWidget(window) {
	constexpr auto kMargin = 34;
	setAttribute(Qt::WA_TransparentForMouseEvents);
	setAttribute(Qt::WA_NoSystemBackground);
	setAttribute(Qt::WA_DeleteOnClose);
	setFocusPolicy(Qt::NoFocus);
	setGeometry(target.marginsAdded(
		QMargins(kMargin, kMargin, kMargin, kMargin)));

	auto &random = *QRandomGenerator::global();
	const auto r = [&] { return random.generateDouble(); };
	const auto w = double(target.width()), h = double(target.height());
	const auto count = std::min(320, int(70 + (w + h) * 0.7));
	_pieces.reserve(count);
	for (auto i = 0; i != count; ++i) {
		auto normal = QPointF();
		auto point = QPointF();
		if (round) {
			const auto a = r() * kTwoPi;
			normal = QPointF(std::cos(a), std::sin(a));
			point = QPointF(w / 2. * (1. + normal.x()), h / 2. * (1. + normal.y()));
		} else {
			auto s = r() * 2. * (w + h);
			if (s < w) {
				point = { s, 0. };
				normal = { 0., -1. };
			} else if ((s -= w) < h) {
				point = { w, s };
				normal = { 1., 0. };
			} else if ((s -= h) < w) {
				point = { s, h };
				normal = { 0., 1. };
			} else {
				point = { 0., s - w };
				normal = { -1., 0. };
			}
		}
		const auto start = point + QPointF(kMargin, kMargin) - normal * 2.;
		const auto fly = 5. + r() * r() * 26.;
		_pieces.push_back({
			start,
			start + normal * fly + QPointF(r() - 0.5, r() - 0.5) * 16.,
			float(r()),
			float(0.8 + r() * 0.8),
		});
	}
	_time.start();
	_timer.setInterval(kFrameMs);
	_timer.callOnTimeout(this, [this] {
		if (_time.elapsed() >= kBurstMs) {
			_timer.stop();
			close();
		} else {
			update();
		}
	});
	_timer.start();
	show();
	raise();
}

void Burst::paintEvent(QPaintEvent *) {
	const auto t = Progress(_time, kBurstMs);
	const auto way = 1.f - (1.f - t) * std::sqrt(1.f - t);
	auto p = QPainter(this);
	p.setRenderHint(QPainter::Antialiasing);
	p.setPen(Qt::NoPen);
	for (const auto &piece : _pieces) {
		p.setBrush(WithAlpha(Fg(), 0.9 * piece.light * (1.f - t)));
		p.drawEllipse(
			piece.from + (piece.to - piece.from) * way,
			piece.size * 0.7,
			piece.size * 0.7);
	}
}

class TypingSpark final : public QWidget {
public:
	TypingSpark(QWidget *window, QPoint center);

protected:
	void paintEvent(QPaintEvent *e) override;

private:
	struct Piece {
		QPointF from;
		QPointF to;
		float light = 0.f;
		float size = 1.f;
	};
	std::vector<Piece> _pieces;
	QElapsedTimer _time;
	QTimer _timer;
	const bool _snow = false;
	const int _life = 0;
};

TypingSpark::TypingSpark(QWidget *window, QPoint center)
: QWidget(window)
, _snow(TypingSnow())
, _life(_snow ? 1100 : 560) {
	constexpr auto kRadius = 58;
	setAttribute(Qt::WA_TransparentForMouseEvents);
	setAttribute(Qt::WA_NoSystemBackground);
	setAttribute(Qt::WA_DeleteOnClose);
	setFocusPolicy(Qt::NoFocus);
	setGeometry(
		center.x() - kRadius,
		center.y() - kRadius,
		kRadius * 2,
		kRadius * 2);

	auto &random = *QRandomGenerator::global();
	const auto r = [&] { return random.generateDouble(); };
	const auto count = _snow ? (1 + int(r() * 2)) : (22 + int(r() * 10));
	_pieces.reserve(count);
	const auto origin = QPointF(kRadius, kRadius);
	for (auto i = 0; i != count; ++i) {
		const auto angle = -3.14159 * 0.95 + r() * 3.14159 * 0.9;
		const auto speed = 10. + r() * r() * 40.;
		_pieces.push_back({
			origin + QPointF((r() - 0.5) * 4., (r() - 0.5) * 8.),
			origin + QPointF(
				std::cos(angle) * speed,
				std::sin(angle) * speed - 6.),
			float(0.55 + r() * 0.45),
			float(_snow ? (3.2 + r() * 3.6) : (0.9 + r() * 1.1)),
		});
	}
	_time.start();
	_timer.setInterval(kFrameMs);
	_timer.callOnTimeout(this, [this] {
		if (_time.elapsed() >= _life) {
			_timer.stop();
			close();
		} else {
			update();
		}
	});
	_timer.start();
	show();
	raise();
}

void TypingSpark::paintEvent(QPaintEvent *) {
	const auto t = Progress(_time, _life);
	const auto way = 1.f - (1.f - t) * (1.f - t);
	auto p = QPainter(this);
	p.setRenderHint(QPainter::Antialiasing);
	p.setPen(Qt::NoPen);
	for (const auto &piece : _pieces) {
		p.setBrush(WithAlpha(Fg(), 0.94 * piece.light * (1.f - t)));
		const auto pos = piece.from + (piece.to - piece.from) * way
			+ QPointF(0., (_snow ? 26. : 12.) * t * t);
		if (_snow) {
			PaintFlake(
				p,
				pos,
				piece.size,
				piece.light * 9. + t * 1.5,
				WithAlpha(FlakeColor(), 0.42 * piece.light * (1.f - t)));
			continue;
		}
		p.drawEllipse(pos, piece.size * 0.75, piece.size * 0.75);
	}
}

class Watcher final : public QObject {
public:
	using QObject::QObject;

protected:
	bool eventFilter(QObject *object, QEvent *e) override {
		const auto type = e->type();
		if (type != QEvent::MouseMove && type != QEvent::Wheel
			&& type != QEvent::MouseButtonPress && type != QEvent::KeyPress) {
			return false;
		}
		if (!Enabled()) {
			return false;
		}
		if (type == QEvent::MouseButtonPress) {
			pressed(object, static_cast<QMouseEvent*>(e));
		} else if (type == QEvent::MouseMove) {
			if (InteractiveSand()) {
				moved(object, static_cast<QMouseEvent*>(e));
			}
		} else if (type == QEvent::Wheel) {
			if (InteractiveSand()) {
				scrolled(object, static_cast<QWheelEvent*>(e));
			}
		} else if (type == QEvent::KeyPress) {
			if (TypingSparks()) {
				typed(object, static_cast<QKeyEvent*>(e));
			}
		}
		return false;
	}

private:
	QElapsedTimer _lastSpark;

	void pressed(QObject *object, QMouseEvent *e) {
		if (!Bursts()) {
			return;
		}
#ifndef SAND_TEST
		const auto button = dynamic_cast<Ui::AbstractButton*>(object);
#else
		const auto button = dynamic_cast<QAbstractButton*>(object);
#endif
		if (!button || e->button() != Qt::LeftButton) {
			return;
		}
		const auto widget = static_cast<QWidget*>(button);
		const auto window = widget->window();
		if (!widget->isVisible()
			|| !window
			|| window == widget
			|| widget->width() > 720
			|| widget->height() > 200) {
			return;
		}
		const auto smallSide = std::abs(widget->width() - widget->height()) < 4;
		new Burst(
			window,
			QRect(widget->mapTo(window, QPoint()), widget->size()),
			smallSide);
	}

	// Qt propagates ignored input up the parent chain. Only the original
	// hit widget can drive the nearest visible sand surface.
	QWidget *hitReceiver(QObject *object, QPoint global) {
		const auto receiver = qobject_cast<QWidget*>(object);
		if (!receiver || !receiver->isVisible() || Scenes().empty()) {
			return nullptr;
		}
		const auto window = receiver->window();
		const auto point = window->mapFromGlobal(global);
		if (!window->rect().contains(point)) {
			return nullptr;
		}
		const auto hit = window->childAt(point);
		if ((hit ? hit : window) != receiver) {
			return nullptr;
		}
		return receiver;
	}

	Scene *targetScene(QWidget *receiver) {
		for (auto widget = receiver; widget; widget = widget->parentWidget()) {
			for (const auto &scene : Scenes()) {
				if (scene->widget == widget) {
					return scene.get();
				}
			}
			if (widget->isWindow()) {
				break;
			}
		}
		return nullptr;
	}

	void moved(QObject *object, QMouseEvent *e) {
		const auto globalPos = e->globalPosition().toPoint();
		const auto receiver = hitReceiver(object, globalPos);
		if (!receiver) {
			return;
		}
		const auto target = targetScene(receiver);
		for (const auto &scene : Scenes()) {
			if (!scene->widget || !scene->widget->isVisible()) {
				continue;
			}
			if (scene.get() != target) {
				if (scene->hasPointer) {
					scene->hasPointer = false;
					scene->dirty = true;
					scene->widget->update(Around(*scene, scene->pointer));
				}
				continue;
			}
			if (scene->chat) {
				// The messages above would be painted again and again.
				continue;
			}
			const auto local = QPointF(scene->widget->mapFromGlobal(globalPos));
			if (!scene->hasPointer
				|| std::hypot(
					local.x() - scene->pointer.x(),
					local.y() - scene->pointer.y()) >= 3.0) {
				// Only the sand near the pointer moves, the rest stays.
				scene->touched |= Around(*scene, local);
				if (scene->hasPointer) {
					scene->touched |= Around(*scene, scene->pointer);
				}
				scene->pointer = local;
				scene->hasPointer = true;
				if (!scene->touching) {
					scene->touching = true;
					QWidget *w = scene->widget;
					QTimer::singleShot(scene->interval, w, [w] {
						auto &scene = SceneFor(w);
						scene.touching = false;
						scene.dirty = true;
						w->update(std::exchange(scene.touched, QRect()));
					});
				}
			}
		}
	}

	void scrolled(QObject *object, QWheelEvent *e) {
		const auto dy = float(e->angleDelta().y());
		if (std::abs(dy) < 1.f) {
			return;
		}
		ScrollClock().start();
		const auto scene = targetScene(hitReceiver(object, e->globalPosition().toPoint()));
		if (!scene || scene->chat) {
			// All the grains again for each step make a chat slow to scroll.
			return;
		}
		const auto kick = std::clamp(dy / 1200.f, -0.14f, 0.14f);
		scene->scrollOffset = std::clamp(
			scene->scrollOffset + kick,
			-0.35f,
			0.35f);
		scene->dirty = true;
		if (!scene->scheduled) {
			scene->scheduled = true;
			QWidget *w = scene->widget;
			QTimer::singleShot(scene->interval, w, [w] {
				SceneFor(w).scheduled = false;
				w->update();
			});
		}
	}

	void typed(QObject *object, QKeyEvent *e) {
		// A held key, control sequence or deletion isn't a new glyph.
		// Leave key dispatch and autorepeat in the editor untouched.
		if (e->isAutoRepeat()
			|| e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter
			|| e->key() == Qt::Key_Backspace || e->key() == Qt::Key_Delete
			|| (e->modifiers() & Qt::MetaModifier)
			|| ((e->modifiers() & Qt::ControlModifier)
				&& !(e->modifiers() & Qt::AltModifier))) {
			return;
		}
		const auto text = e->text();
		if (text.isEmpty() || (!text.front().isPrint() && !text.front().isHighSurrogate())
			|| text.front().isSpace()
			|| (_lastSpark.isValid() && _lastSpark.elapsed() < 70)) {
			return;
		}
		auto widget = qobject_cast<QWidget*>(object);
		if (!widget || !widget->isVisible()) {
			return;
		}
		const auto window = widget->window();
		if (!window || window == widget) {
			return;
		}
		QPoint caret;
		if (auto te = qobject_cast<QTextEdit*>(widget)) {
			caret = te->viewport()->mapTo(window, te->cursorRect().center());
		} else if (auto pte = qobject_cast<QPlainTextEdit*>(widget)) {
			caret = pte->viewport()->mapTo(window, pte->cursorRect().center());
		} else if (auto le = qobject_cast<QLineEdit*>(widget)) {
			caret = le->mapTo(window, QPoint(std::min(le->width() - 12, std::max(12, le->cursorPosition() * 7)), le->height() / 2));
		} else {
			return;
		}
		_lastSpark.start();
		new TypingSpark(window, caret);
	}

};

} // namespace

#ifndef SAND_TEST
QColor Bg() { return st::titleBg->c; }
QColor Panel() { return st::historyComposeAreaBg->c; }
QColor Rail() { return st::sideBarBg->c; }
QColor Hover() { return st::windowBgRipple->c; }
QColor Fg() { return st::windowBoldFg->c; }
QColor Sub() { return st::windowSubTextFg->c; }
QColor Accent() { return st::activeButtonBg->c; }
QColor OnAccent() { return st::activeButtonFg->c; }
#else
QColor Bg() { return qEnvironmentVariableIsEmpty("LIGHT") ? QColor(0, 0, 0) : QColor(255, 255, 255); }
QColor Panel() { return QColor(0x1c, 0x1c, 0x1e); }
QColor Rail() { return QColor(0x19, 0x19, 0x1b); }
QColor Hover() { return QColor(0x33, 0x33, 0x37); }
QColor Fg() { return qEnvironmentVariableIsEmpty("LIGHT") ? QColor(255, 255, 255) : QColor(0, 0, 0); }
QColor Sub() { return QColor(0x8e, 0x8e, 0x93); }
QColor Accent() { return Fg(); }
QColor OnAccent() { return Bg(); }
#endif

// The sand is counted as light on black, here it gets the colours of the theme.
void Tint(QImage &image) {
	const auto from = Bg(), to = Fg();
	if (from == QColor(0, 0, 0) && to == QColor(255, 255, 255)) {
		return;
	}
	QRgb table[256];
	for (auto i = 0; i != 256; ++i) {
		table[i] = Mix(from, to, i / 255.).rgb();
	}
	for (auto y = 0; y != image.height(); ++y) {
		const auto line = reinterpret_cast<QRgb*>(image.scanLine(y));
		for (auto x = 0; x != image.width(); ++x) {
			line[x] = table[qRed(line[x])];
		}
	}
}

namespace {

// The lamps of the tree blink, only they are painted again.
void PaintLamps(QPainter &p, QWidget *widget, QSize fill, bool moving) {
	constexpr auto kLamps = 84;
	const auto w = double(fill.width()), h = double(fill.height());
	const auto large = fill.height() > 300;
	if (!large) {
		return;
	}
	const auto scale = std::min(w * 0.52, h * 0.48);
	const auto time = Clock() / 1000.;
	auto region = QRegion();
	static auto Glow = QImage();
	static auto GlowColor = QColor();
	const auto size = scale * 0.036;
	const auto side = int(std::ceil(2. * size * widget->devicePixelRatioF()));
	if (side <= 0) {
		return;
	} else if (Glow.width() != side || GlowColor != Fg()) {
		GlowColor = Fg();
		Glow = QImage(side, side, QImage::Format_ARGB32_Premultiplied);
		Glow.fill(Qt::transparent);
		auto gradient = QRadialGradient(
			QPointF(side / 2., side / 2.),
			side / 2.);
		gradient.setColorAt(0., WithAlpha(Fg(), 0.9));
		gradient.setColorAt(0.22, WithAlpha(Fg(), 0.5));
		gradient.setColorAt(1., WithAlpha(Fg(), 0.));
		auto q = QPainter(&Glow);
		q.fillRect(Glow.rect(), gradient);
	}
	p.save();
	p.setRenderHint(QPainter::SmoothPixmapTransform);
	for (auto i = 0; i != kLamps; ++i) {
		const auto t = 0.08 + 0.92 * i / double(kLamps - 1);
		const auto a = t * kTwoPi * 4.6;
		if (std::sin(a) < 0.) {
			continue;
		}
		const auto q = (0.05 + 0.72 * t) * 0.86 * kTreeScale;
		const auto z = std::sin(a) * q;
		const auto y = (-0.95 + 1.7 * t) * kTreeScale + kTreeShift;
		const auto depth = 3.4 / (3.4 - (z * 0.985 - y * 0.169));
		const auto center = QPointF(
			w / 2. + std::cos(a) * q * depth * scale,
			h * 0.47 + (y * 0.985 + z * 0.169) * depth * scale);
		const auto light = 0.5 + 0.5 * std::sin(time * 2.1 + i * 2.4);
		const auto place = QRectF(
			center - QPointF(size, size),
			QSizeF(size, size) * 2.);
		p.setOpacity(light * light * 0.75);
		p.drawImage(place, Glow);
		region += place.toAlignedRect();
	}
	p.restore();
	if (!moving) {
		// Below an opened chat all the messages would be painted again.
		return;
	}
	static auto Waiting = std::vector<QPointer<QWidget>>();
	if (std::find(begin(Waiting), end(Waiting), widget) != end(Waiting)) {
		return;
	}
	Waiting.push_back(widget);
	QTimer::singleShot(WeakState() ? 400 : 160, widget, [=] {
		Waiting.erase(
			std::remove_if(begin(Waiting), end(Waiting), [&](const auto &w) {
				return !w || (w == widget);
			}),
			end(Waiting));
		if (widget->isVisible() && widget->window()->isActiveWindow()) {
			widget->update(region);
		}
	});
}

} // namespace

void Start() {
	static auto Started = false;
	if (Started || !QCoreApplication::instance()) {
		return;
	}
	Started = true;
	const auto application = QCoreApplication::instance();
	application->installEventFilter(new Watcher(application));
#ifndef SAND_TEST
	Liquid::Start(Weak());
	if (Liquid::On()) {
		Ui::SandGlass = [](
				QPainter &p,
				const QRect &rect,
				double radius,
				const QColor &color,
				double opacity) {
			if (color.alpha() < 250
				|| std::abs(color.lightness() - Bg().lightness()) > 76
				|| std::min(rect.width(), rect.height()) < style::ConvertScale(24)) {
				return;
			}
			const auto was = p.opacity();
			p.setOpacity(was * opacity);
			Liquid::Glass(p, rect, radius);
			p.setOpacity(was);
		};
		Ui::SandCover = [](QPainter &p, const QRect &rect, bool again) {
			if (again) {
				Liquid::Again(p);
			} else {
				Liquid::Cover(p, rect);
			}
		};
	}
#endif
}

void PaintBackground(
		QPainter &p,
		QWidget *widget,
		QSize fill,
		QRect clip,
		quint64 chat) {
	p.fillRect(clip, Bg());
	if (fill.isEmpty()) {
		return;
	}
	auto &scene = SceneFor(widget);
	const auto colors = Bg().rgb() ^ (Fg().rgb() << 1);
	if (scene.colors != colors) {
		scene.colors = colors;
		scene.dirty = true;
	}
	const auto forced = ForcedForm();
	const auto targetForm = (forced >= 0 && forced < kTreeForm)
		? forced
		: (chat ? int((chat % 1000003) % kForms) : 0);
	if (!scene.started || scene.chat != chat || scene.to != targetForm) {
		scene.from = scene.started ? scene.to : ((targetForm + 1) % kForms);
		scene.to = targetForm;
		scene.chat = chat;
		scene.started = true;
		scene.dirty = true;
		if (Enabled() && scene.from != scene.to) {
			scene.morph.start();
		} else {
			scene.morph.invalidate();
			scene.from = scene.to;
		}
	}
	const auto ratio = widget->devicePixelRatioF();
	const auto moving = (Progress(scene.morph, kMorphMs) < 1.f)
		|| (Progress(scene.wave, kWaveMs) < 1.f)
		|| (scene.scrollOffset != 0.f);
	if (moving
		|| scene.dirty
		|| scene.size != fill
		|| scene.cache.devicePixelRatio() != ratio) {
		const auto started = Clock();
		Render(scene, fill, ratio);
		Tint(scene.cache);
		Spent(Clock() - started);
		scene.dirty = moving;
		if (moving) {
			// Weak computers get less frames instead of a lag.
			const auto now = Clock();
			const auto passed = now - std::exchange(scene.painted, now);
			if (passed < 200) {
				scene.interval = (passed > 40)
					? std::min(scene.interval + 4, 40)
					: std::max(scene.interval - 1, Frame());
			}
		}
	}
	p.setClipRect(clip, Qt::IntersectClip);
	p.drawImage(0, 0, scene.cache);
	if (scene.to == kTreeForm && !moving && Enabled()) {
		PaintLamps(p, widget, fill, !chat);
	}
	Air::Ensure(widget);
	if ((moving || scene.dirty) && !scene.scheduled) {
		scene.scheduled = true;
		QTimer::singleShot(scene.interval, widget, [=] {
			SceneFor(widget).scheduled = false;
			widget->update();
		});
	}
}

void Pulse(QWidget *widget) {
	if (!Enabled()) {
		return;
	}
	auto &scene = SceneFor(widget);
	scene.wave.start();
	scene.dirty = true;
	widget->update();
}

namespace {

struct LinesListener {
	QPointer<QObject> context;
	std::function<void()> callback;
};

bool &ThreeLineState() {
	static bool loaded = false;
	static bool value = false;
	if (!loaded) {
		loaded = true;
		value = QSettings(QStringLiteral("woyd"), QStringLiteral("Sandgram"))
			.value(QStringLiteral("threeLineChatList"), false)
			.toBool();
	}
	return value;
}

std::vector<LinesListener> &LinesListeners() {
	static auto Result = std::vector<LinesListener>();
	return Result;
}

} // namespace

bool ThreeLineChatList() {
	return ThreeLineState();
}

void SetThreeLineChatList(bool enabled) {
	auto &state = ThreeLineState();
	if (state == enabled) {
		return;
	}
	state = enabled;
	QSettings(QStringLiteral("woyd"), QStringLiteral("Sandgram"))
		.setValue(QStringLiteral("threeLineChatList"), enabled);
	auto &list = LinesListeners();
	list.erase(
		std::remove_if(begin(list), end(list), [](const auto &entry) {
			return !entry.context;
		}),
		end(list));
	const auto copy = list;
	for (const auto &entry : copy) {
		if (entry.context && entry.callback) {
			entry.callback();
		}
	}
}

void OnChatListLinesChanged(QObject *context, std::function<void()> callback) {
	if (!context || !callback) {
		return;
	}
	LinesListeners().push_back({ context, std::move(callback) });
}

namespace {

[[nodiscard]] QSettings Stored() {
	return QSettings(QStringLiteral("woyd"), QStringLiteral("Sandgram"));
}

int &ProfileSandState() {
	static auto Value = Stored().value(
		QStringLiteral("profileSand"),
		1).toInt();
	return Value;
}

bool &ProfileTouchState() {
	static auto Value = Stored().value(
		QStringLiteral("profileTouch"),
		true).toBool();
	return Value;
}

bool &BurstsState() {
	static auto Value = Stored().value(
		QStringLiteral("bursts"),
		true).toBool();
	return Value;
}

} // namespace

bool Weak() {
	return WeakState();
}

bool Scrolling() {
	const auto &clock = ScrollClock();
	return clock.isValid() && (clock.elapsed() < 260);
}

int Winter() {
	return WinterState();
}

void SetWinter(int level) {
	level = std::clamp(level, 0, 3);
	if (WinterState() == level) {
		return;
	}
	WinterState() = level;
	Stored().setValue(QStringLiteral("winter"), level);
	for (const auto &scene : Scenes()) {
		if (scene->widget) {
			scene->widget->window()->update();
			scene->widget->update();
		}
	}
}


void SetWeak(bool enabled) {
	if (WeakState() == enabled) {
		return;
	}
	WeakState() = enabled;
	Stored().setValue(QStringLiteral("weak"), enabled);
#ifndef SAND_TEST
	Liquid::SetWeak(enabled);
#endif
	for (const auto &scene : Scenes()) {
		if (scene->widget) {
			scene->interval = Frame();
			scene->dirty = true;
			scene->widget->update();
		}
	}
}

int ProfileSand() {
	return ProfileSandState();
}

void SetProfileSand(int mode) {
	ProfileSandState() = mode;
	Stored().setValue(QStringLiteral("profileSand"), mode);
}

bool ProfileTouch() {
	return ProfileTouchState();
}

void SetProfileTouch(bool enabled) {
	ProfileTouchState() = enabled;
	Stored().setValue(QStringLiteral("profileTouch"), enabled);
}

bool Bursts() {
	return BurstsState();
}

void SetBursts(bool enabled) {
	BurstsState() = enabled;
	Stored().setValue(QStringLiteral("bursts"), enabled);
}

bool &PhotoLightState() {
	static auto Value = Stored().value(
		QStringLiteral("photoLight"),
		true).toBool();
	return Value;
}

bool PhotoLight() {
	return PhotoLightState() && !Weak();
}

void SetPhotoLight(bool enabled) {
	PhotoLightState() = enabled;
	Stored().setValue(QStringLiteral("photoLight"), enabled);
}

// The light never leaves the lines of its own message, so other messages
// may be painted without it.
void PaintLight(
		QPainter &p,
		QRect bubble,
		int left,
		int right,
		const QColor &color) {
	if (!color.isValid() || bubble.isEmpty()) {
		return;
	}
	const auto reach = double(style::ConvertScale(84));
	const auto half = bubble.height() / 2.;
	// The light of a dark photo must be seen on the black background too.
	auto light = color;
	const auto value = light.valueF();
	if (value < 0.82) {
		light = QColor::fromHsvF(
			std::max(light.hsvHueF(), decltype(light.hsvHueF())(0)),
			light.hsvSaturationF() * 0.92,
			0.82);
	}
	auto gradient = QRadialGradient(QPointF(), 1.);
	constexpr auto kSteps = 8;
	for (auto i = 0; i <= kSteps; ++i) {
		const auto x = i / double(kSteps);
		const auto y = (1. - x) * (1. - x);
		gradient.setColorAt(x, WithAlpha(light, 0.88 * y));
	}
	const auto side = [&](double x, QRectF clip) {
		if (clip.width() <= 0.) {
			return;
		}
		p.save();
		p.setClipRect(clip, Qt::IntersectClip);
		p.translate(x, bubble.y() + half);
		p.scale(reach, half);
		p.fillRect(QRectF(-1., -1., 2., 2.), gradient);
		p.restore();
	};
	const auto edge = double(style::ConvertScale(8));
	const auto from = std::max(bubble.x() - reach, double(left));
	side(bubble.x() + edge, QRectF(
		from,
		bubble.y(),
		bubble.x() + edge * 2. - from,
		bubble.height()));
	const auto end = bubble.x() + bubble.width();
	const auto till = std::min(end + reach, double(right));
	side(end - edge, QRectF(
		end - edge * 2.,
		bubble.y(),
		till - end + edge * 2.,
		bubble.height()));
}

QString OwnWord() {
	return Stored().value(QStringLiteral("ownWord")).toString();
}

void SetOwn(const QString &word, const QString &picture) {
	auto settings = Stored();
	settings.setValue(QStringLiteral("ownWord"), word);
	settings.setValue(QStringLiteral("ownPicture"), picture);
	Forms().erase(kOwnForm);
	SetForcedForm(-1);
	SetForcedForm(kOwnForm);
}

namespace {

int &ForcedFormState() {
	static bool loaded = false;
	static int value = -1;
	if (!loaded) {
		loaded = true;
		value = std::clamp(
			QSettings(QStringLiteral("woyd"), QStringLiteral("Sandgram"))
				.value(QStringLiteral("forcedForm"), -1)
				.toInt(),
			-1,
			kTreeForm);
		if (value == kTreeForm) {
			value = -1;
		}
	}
	return value;
}

bool &InteractiveSandState() {
	static bool loaded = false;
	static bool value = false;
	if (!loaded) {
		loaded = true;
		value = QSettings(QStringLiteral("woyd"), QStringLiteral("Sandgram"))
			.value(QStringLiteral("interactiveSand"), false)
			.toBool();
	}
	return value;
}

bool &TypingSnowState() {
	static auto Value = false;
	return Value;
}

bool &TypingSparksState() {
	static bool loaded = false;
	static bool value = true;
	if (!loaded) {
		loaded = true;
		value = QSettings(QStringLiteral("woyd"), QStringLiteral("Sandgram"))
			.value(QStringLiteral("typingSparks"), true)
			.toBool();
	}
	return value;
}

} // namespace

int ForcedForm() {
	return ForcedFormState();
}

void SetForcedForm(int form) {
	const auto clamped = std::clamp(form, -1, kTreeForm);
	auto &state = ForcedFormState();
	if (state == clamped) {
		return;
	}
	state = clamped;
	QSettings(QStringLiteral("woyd"), QStringLiteral("Sandgram"))
		.setValue(QStringLiteral("forcedForm"), clamped);
	for (const auto &scene : Scenes()) {
		if (!scene->widget) {
			continue;
		}
		scene->dirty = true;
		scene->widget->update();
	}
}

QString FormName(int form) {
	switch (form) {
	case 0: return Word("Black hole", "Чёрная дыра");
	case 1: return Word("Galaxy", "Галактика");
	case 2: return Word("Planet", "Планета");
	case 3: return Word("Flower", "Цветок");
	case 4: return Word("Ring", "Кольцо");
	case 5: return Word("Funnel", "Воронка");
	case 6: return Word("Knot", "Узел");
	case 7: return Word("Eclipse", "Затмение");
	case kOwnForm: return Word("Own", "Своя");
	case kTreeForm: return Word("Fir tree", "Ёлка");
	default: return Word("Auto (by chat)", "Авто (по чату)");
	}
}

int FormCount() {
	return kForms;
}

bool InteractiveSand() {
	return InteractiveSandState();
}

void SetInteractiveSand(bool enabled) {
	auto &state = InteractiveSandState();
	if (state == enabled) {
		return;
	}
	state = enabled;
	QSettings(QStringLiteral("woyd"), QStringLiteral("Sandgram"))
		.setValue(QStringLiteral("interactiveSand"), enabled);
	for (const auto &scene : Scenes()) {
		if (!scene->widget) {
			continue;
		}
		scene->hasPointer = false;
		scene->scrollOffset = 0.f;
		scene->dirty = true;
		scene->widget->update();
	}
}

bool TypingSparks() {
	return TypingSparksState();
}

bool TypingSnow() {
	static const auto Loaded = [] {
		TypingSnowState() = Stored().value(
			QStringLiteral("typingSnow"),
			false).toBool();
		return true;
	}();
	Q_UNUSED(Loaded);
	return TypingSnowState();
}

void SetTypingSnow(bool enabled) {
	TypingSnowState() = enabled;
	Stored().setValue(QStringLiteral("typingSnow"), enabled);
}

void SetTypingSparks(bool enabled) {
	auto &state = TypingSparksState();
	if (state == enabled) {
		return;
	}
	state = enabled;
	QSettings(QStringLiteral("woyd"), QStringLiteral("Sandgram"))
		.setValue(QStringLiteral("typingSparks"), enabled);
}

namespace {

[[nodiscard]] int Scaled(int value) {
#ifndef SAND_TEST
	return style::ConvertScale(value);
#else
	return value;
#endif
}

[[nodiscard]] QRect RowRect(QRect rect) {
	return rect.marginsRemoved(QMargins(
		Scaled(6),
		Scaled(1),
		Scaled(6),
		Scaled(1)));
}

// How dark the header of a chat is at its bottom edge.
constexpr auto kUnderEnd = 0.5;

class FadeWidget final : public QWidget {
public:
	explicit FadeWidget(QWidget *parent) : QWidget(parent) {
		setObjectName(QStringLiteral("sandFade"));
		setAttribute(Qt::WA_TransparentForMouseEvents);
		setAttribute(Qt::WA_NoSystemBackground);
		setFocusPolicy(Qt::NoFocus);
	}

protected:
	void paintEvent(QPaintEvent *e) override {
		// Eased steps, a plain gradient has a visible edge.
		const auto from = property("sandUnder").toBool() ? kUnderEnd : 1.;
		auto gradient = QLinearGradient(0, 0, 0, height());
		constexpr auto kSteps = 12;
		for (auto i = 0; i <= kSteps; ++i) {
			const auto x = i / double(kSteps);
			auto color = Bg();
			color.setAlphaF(
				from * (1. - x * x * x * (x * (x * 6. - 15.) + 10.)));
			gradient.setColorAt(x, color);
		}
		QPainter(this).fillRect(rect(), gradient);
	}

};

class AppearWidget final : public QWidget {
public:
	explicit AppearWidget(QWidget *parent) : QWidget(parent) {
		setObjectName(QStringLiteral("sandAppear"));
		setAttribute(Qt::WA_TransparentForMouseEvents);
		setAttribute(Qt::WA_NoSystemBackground);
		setFocusPolicy(Qt::NoFocus);
	}

protected:
	void paintEvent(QPaintEvent *e) override {
		if (!_clock.isValid()) {
			_clock.start();
		}
		const auto passed = _clock.elapsed() / 240.;
		if (passed >= 1.) {
			hide();
			deleteLater();
			return;
		}
		const auto left = (1. - passed) * (1. - passed);
		auto color = Bg();
		color.setAlphaF(0.9 * left);
		QPainter(this).fillRect(e->rect(), color);
		QTimer::singleShot(kFrameMs, this, [=] { update(); });
	}

private:
	QElapsedTimer _clock;

};

// Black corners over the first and the last card.
class CardEdge final : public QWidget {
public:
	CardEdge(QWidget *parent, bool top, int radius)
	: QWidget(parent)
	, _top(top)
	, _radius(radius) {
		setAttribute(Qt::WA_TransparentForMouseEvents);
		setAttribute(Qt::WA_NoSystemBackground);
		setFocusPolicy(Qt::NoFocus);
		parent->installEventFilter(this);
		place();
		show();
	}

protected:
	bool eventFilter(QObject *object, QEvent *e) override {
		if (object == parentWidget()) {
			if (e->type() == QEvent::Resize) {
				place();
			} else if (e->type() == QEvent::ChildAdded
				&& static_cast<QChildEvent*>(e)->child() != this
				&& !_raising) {
				_raising = true;
				QTimer::singleShot(0, this, [=] {
					_raising = false;
					raise();
				});
			}
		}
		return QWidget::eventFilter(object, e);
	}
	void paintEvent(QPaintEvent *e) override {
		const auto radius = double(Scaled(_radius));
		auto path = QPainterPath();
		path.addRect(rect());
		auto card = QPainterPath();
		card.addRoundedRect(
			QRectF(
				0,
				_top ? 0. : (height() - 3 * radius),
				width(),
				3 * radius),
			radius,
			radius);
		auto p = QPainter(this);
		p.setRenderHint(QPainter::Antialiasing);
		p.fillPath(path.subtracted(card), Bg());
	}

private:
	void place() {
		const auto parent = parentWidget();
		const auto height = Scaled(_radius);
		setGeometry(
			0,
			_top ? 0 : (parent->height() - height),
			parent->width(),
			height);
		raise();
	}

	const bool _top = false;
	const int _radius = 14;
	bool _raising = false;

};

} // namespace

namespace {

// Rounded borders of the chats list, black corners lie over the rows.
class PanelEdge final : public QWidget {
public:
	explicit PanelEdge(QWidget *parent) : QWidget(parent) {
		setAttribute(Qt::WA_TransparentForMouseEvents);
		setAttribute(Qt::WA_NoSystemBackground);
		setFocusPolicy(Qt::NoFocus);
		parent->installEventFilter(this);
		place();
		show();
	}

protected:
	bool eventFilter(QObject *object, QEvent *e) override {
		if (object == parentWidget()) {
			if (e->type() == QEvent::Resize) {
				place();
			} else if (e->type() == QEvent::ChildAdded) {
				QTimer::singleShot(0, this, [=] { raise(); });
			}
		}
		return QWidget::eventFilter(object, e);
	}
	void paintEvent(QPaintEvent *e) override {
		const auto radius = double(Scaled(27));
		auto outer = QPainterPath();
		outer.addRect(rect());
		auto inner = QPainterPath();
		inner.addRoundedRect(
			QRectF(rect()).marginsRemoved({
				0.,
				double(Scaled(6)),
				double(Scaled(4)),
				double(Scaled(16)) }),
			radius,
			radius);
		auto p = QPainter(this);
		p.setRenderHint(QPainter::Antialiasing);
		p.fillPath(outer.subtracted(inner), Bg());
	}

private:
	void place() {
		// Only the border is covered, the middle is not repainted.
		setGeometry(parentWidget()->rect());
		const auto side = Scaled(27);
		const auto inside = rect().marginsRemoved({
			0,
			side + Scaled(6),
			Scaled(4),
			side + Scaled(16) });
		const auto center = rect().marginsRemoved({
			side,
			Scaled(6),
			side + Scaled(4),
			Scaled(16) });
		setMask(QRegion(rect()).subtracted(inside).subtracted(center));
		raise();
	}

};

} // namespace

void RoundPanel(QWidget *widget) {
	new PanelEdge(widget);
}

QColor Blend(const QColor &a, const QColor &b, double part) {
	return Mix(a, b, part);
}

void PaintSpin(
		QPainter &p,
		QRect rect,
		int form,
		double angle,
		const QColor &color) {
	if (rect.isEmpty()) {
		return;
	}
	constexpr auto kLevels = 4;
	const auto count = Weak() ? 1800 : 4200;
	const auto grains = BuildForm(
		std::clamp(form, 0, kForms - 1),
		float(std::fmod(angle, double(kTwoPi))),
		count);
	const auto center = QRectF(rect).center();
	const auto scale = std::min(rect.width() / 3.3, rect.height() / 2.2);
	auto points = std::array<std::vector<QPointF>, kLevels>();
	for (const auto &grain : grains) {
		if (grain.light > 0.f) {
			const auto level = std::clamp(
				int(grain.light * kLevels / 0.9f),
				0,
				kLevels - 1);
			points[level].push_back(
				center + QPointF(grain.x * scale, grain.y * scale));
		}
	}
	p.save();
	p.setRenderHint(QPainter::Antialiasing);
	for (auto i = 0; i != kLevels; ++i) {
		if (points[i].empty()) {
			continue;
		}
		auto pen = QPen(WithAlpha(color, 0.35 + 0.65 * i / (kLevels - 1)));
		pen.setWidthF(style::ConvertScale(10) / 10. * (0.95 + 0.15 * i));
		pen.setCapStyle(Qt::RoundCap);
		p.setPen(pen);
		p.drawPoints(points[i].data(), int(points[i].size()));
	}
	p.restore();
}

int CardSide() {
	return Scaled(12);
}

// The card itself, below everything: labels and skips have no background.
class CardFill final : public QObject {
public:
	explicit CardFill(QWidget *parent) : QObject(parent) {
		parent->installEventFilter(this);
	}

protected:
	bool eventFilter(QObject *object, QEvent *e) override {
		if (object == parent() && e->type() == QEvent::Paint) {
			auto p = QPainter(static_cast<QWidget*>(object));
			p.fillRect(static_cast<QPaintEvent*>(e)->rect(), st::windowBg->c);
		}
		return QObject::eventFilter(object, e);
	}

};

void Cards(QWidget *inner, int radius) {
	if (!inner || inner->property("sandCards").toBool()) {
		return;
	}
	inner->setProperty("sandCards", true);
	new CardFill(inner);
	new CardEdge(inner, true, radius);
	new CardEdge(inner, false, radius);
}

int Gap() {
	return Scaled(8);
}

void PaintPanel(QPainter &p, QRect rect, const QColor &color, int radius) {
	const auto round = radius ? radius : (rect.height() / 2.);
	auto fill = color;
#ifndef SAND_TEST
	if (Liquid::On()) {
		const auto light = Bg().lightness();
		Liquid::SetLight(light > 128);
		if (color.alpha() == 255
			&& std::abs(color.lightness() - light) < 76
			&& std::min(rect.width(), rect.height()) >= Scaled(20)) {
			Liquid::Glass(p, rect, round);
			if (color == Panel() || color == Rail()) {
				// Nothing is mixed to the light that is behind the glass.
				fill = Bg();
			}
		}
	}
#endif
	p.save();
	p.setRenderHint(QPainter::Antialiasing);
	p.setPen(Qt::NoPen);
	p.setBrush(fill);
	p.drawRoundedRect(rect, round, round);
	p.restore();
}

void PaintPill(QPainter &p, QRect rect, int radius) {
	PaintPanel(p, rect, Panel(), radius);
}

void PaintCircle(QPainter &p, QRect rect, const QColor &color) {
	const auto size = std::min(rect.width(), rect.height());
	auto circle = QRect(0, 0, size, size);
	circle.moveCenter(rect.center());
	PaintPanel(p, circle, color);
}

void PaintCircle(QPainter &p, QRect rect) {
	PaintCircle(p, rect, Panel());
}

void PaintBubble(
		QPainter &p,
		QPointF center,
		double radius,
		const QColor &tint,
		double phase,
		double jelly) {
	constexpr auto kPoints = 28;
	const auto wobble = 0.03 + 0.1 * std::clamp(jelly, 0., 1.);
	auto points = std::array<QPointF, kPoints>();
	for (auto i = 0; i != kPoints; ++i) {
		const auto a = i * kTwoPi / kPoints;
		const auto r = radius * (1.
			+ wobble * std::sin(2 * a + phase)
			+ wobble * 0.7 * std::sin(3 * a - phase * 0.8 + 1.));
		points[i] = center + QPointF(std::cos(a) * r, std::sin(a) * r);
	}
	const auto between = [&](int i) {
		return (points[i % kPoints] + points[(i + 1) % kPoints]) / 2.;
	};
	auto path = QPainterPath(between(0));
	for (auto i = 1; i <= kPoints; ++i) {
		path.quadTo(points[i % kPoints], between(i));
	}
	path.closeSubpath();

	const auto white = [](double alpha) {
		return QColor(255, 255, 255, int(255 * alpha));
	};
	auto rim = tint.isValid() ? tint : QColor(255, 255, 255);
	rim.setAlphaF(0.3);
	p.save();
	p.setRenderHint(QPainter::Antialiasing);
	auto glass = QRadialGradient(center, radius * 1.06);
	glass.setColorAt(0., white(0.04));
	glass.setColorAt(0.7, white(0.08));
	glass.setColorAt(0.92, rim);
	glass.setColorAt(1., white(0.34));
	p.fillPath(path, glass);
	auto light = QRadialGradient(
		center - QPointF(radius * 0.42, radius * 0.55),
		radius * 0.8);
	light.setColorAt(0., white(0.26));
	light.setColorAt(1., white(0.));
	p.fillPath(path, light);
	auto border = QLinearGradient(
		center - QPointF(radius * 0.8, radius),
		center + QPointF(radius * 0.8, radius));
	border.setColorAt(0., white(0.75));
	border.setColorAt(0.35, white(0.2));
	border.setColorAt(0.65, white(0.16));
	border.setColorAt(1., white(0.6));
	p.setPen(QPen(QBrush(border), 1.));
	p.setBrush(Qt::NoBrush);
	p.drawPath(path);
	p.translate(center);
	p.rotate(-36.);
	p.setPen(Qt::NoPen);
	p.setBrush(white(0.8));
	p.drawEllipse(QPointF(0., -radius * 0.76), radius * 0.24, radius * 0.065);
	p.drawEllipse(QPointF(radius * 0.4, -radius * 0.66), radius * 0.05, radius * 0.05);
	p.restore();
}

void PaintRail(QPainter &p, QRect rect) {
	PaintPanel(p, rect, Rail(), rect.width() / 2);
}

int Side(int width) {
	return Scaled((width < Scaled(520)) ? 10 : 20);
}

int Bottom() {
	return Scaled(14);
}

int Lead(bool button) {
	return Scaled(button ? 4 : 18);
}

void Fade(QWidget *scroll, bool under) {
	if (!scroll) {
		return;
	}
	auto fade = scroll->findChild<QWidget*>(
		QStringLiteral("sandFade"),
		Qt::FindDirectChildrenOnly);
	if (!fade) {
		fade = new FadeWidget(scroll);
		fade->show();
		if (Enabled()) {
			(new AppearWidget(scroll))->show();
		}
	}
	const auto appear = scroll->findChild<QWidget*>(
		QStringLiteral("sandAppear"),
		Qt::FindDirectChildrenOnly);
	if (appear) {
		appear->setGeometry(scroll->rect());
		appear->raise();
	}
	if (fade->property("sandUnder").toBool() != under) {
		fade->setProperty("sandUnder", under);
		fade->update();
	}
	fade->setGeometry(0, 0, scroll->width(), Scaled(under ? 30 : 52));
	fade->raise();
}

void PaintHeadShade(QPainter &p, QRect rect) {
	auto gradient = QLinearGradient(rect.topLeft(), rect.bottomLeft());
	gradient.setColorAt(0., WithAlpha(Bg(), 0.95));
	gradient.setColorAt(0.93, WithAlpha(Bg(), 0.94));
	gradient.setColorAt(1., WithAlpha(Bg(), kUnderEnd));
	p.fillRect(rect, gradient);
}

void PaintUnderShade(QPainter &p, QRect rect) {
	p.fillRect(rect, WithAlpha(Bg(), kUnderEnd));
}

const QImage &ListPiece(QWidget *list, QRect part, int slot) {
	struct Piece {
		QPointer<QWidget> list;
		QRect part;
		QSize size;
		QImage now;
		QImage was;
	};
	static auto Pieces = std::array<Piece, 2>();
	auto &piece = Pieces[slot];
	const auto ratio = style::DevicePixelRatio();
	const auto need = part.size() * ratio;
	const auto good = Scrolling()
		&& (piece.list == list)
		&& (piece.size == list->size())
		&& (piece.part.x() == part.x())
		&& (piece.part.width() == part.width())
		&& piece.part.intersects(part);
	if (good && piece.part == part) {
		return piece.now;
	}
	std::swap(piece.now, piece.was);
	if (piece.now.size() != need || piece.now.devicePixelRatio() != ratio) {
		piece.now = QImage(need, QImage::Format_ARGB32_Premultiplied);
		piece.now.setDevicePixelRatio(ratio);
	}
	piece.now.fill(Qt::transparent);
	auto fresh = QRegion(part);
	if (good) {
		const auto common = part.intersected(piece.part);
		auto q = QPainter(&piece.now);
		q.setCompositionMode(QPainter::CompositionMode_Source);
		q.drawImage(
			common.topLeft() - part.topLeft(),
			piece.was,
			QRect(
				(common.topLeft() - piece.part.topLeft()) * ratio,
				common.size() * ratio));
		fresh -= common;
	}
	piece.list = list;
	piece.part = part;
	piece.size = list->size();
	if (!fresh.isEmpty()) {
		list->render(
			&piece.now,
			fresh.boundingRect().topLeft() - part.topLeft(),
			fresh,
			QWidget::RenderFlags());
	}
	return piece.now;
}

void PaintUnder(QPainter &p, QWidget *list, QRect part, QPoint to) {
	p.drawImage(to, ListPiece(list, part, 0));
}

QColor MainColor(const QImage &picture) {
	if (picture.isNull()) {
		return QColor();
	}
	const auto small1 = picture.scaled(
		40,
		40,
		Qt::IgnoreAspectRatio,
		Qt::SmoothTransformation
	).convertToFormat(QImage::Format_ARGB32);
	auto r = 0., g = 0., b = 0., weight = 0., vivid = 0.;
	for (auto y = 0; y != small1.height(); ++y) {
		const auto line = reinterpret_cast<const QRgb*>(
			small1.constScanLine(y));
		for (auto x = 0; x != small1.width(); ++x) {
			const auto c = line[x];
			if (qAlpha(c) < 128) {
				continue;
			}
			const auto high = std::max({ qRed(c), qGreen(c), qBlue(c) });
			const auto low = std::min({ qRed(c), qGreen(c), qBlue(c) });
			const auto chroma = (high - low) / 255.;
			const auto w = chroma * chroma * (high / 255.) + 0.0004;
			r += qRed(c) * w;
			g += qGreen(c) * w;
			b += qBlue(c) * w;
			weight += w;
			vivid += chroma;
		}
	}
	const auto total = small1.width() * small1.height();
	if (weight <= 0. || vivid / total < 0.045) {
		return QColor();
	}
	auto h = 0.f, s = 0.f, v = 0.f;
	QColor(
		int(std::lround(r / weight)),
		int(std::lround(g / weight)),
		int(std::lround(b / weight))).getHsvF(&h, &s, &v);
	return QColor::fromHsvF(
		std::max(h, 0.f),
		std::min(s * 1.08f, 0.85f),
		std::clamp(v, 0.55f, 0.85f));
}

QLinearGradient TintGradient(const QColor &tint, int height) {
	auto result = QLinearGradient(0, 0, 0, std::max(height, 1));
	result.setColorAt(0., Mix(Bg(), tint, 0.78));
	result.setColorAt(0.32, Mix(Bg(), tint, 0.54));
	result.setColorAt(0.66, Mix(Bg(), tint, 0.24));
	result.setColorAt(1., Bg());
	return result;
}

QString Word(const char *english, const char *russian) {
#ifndef SAND_TEST
	// Some lists are filled before the application exists.
	const auto native = Core::IsAppLaunched()
		? Lang::Id().startsWith(QLatin1String("ru"))
		: (QLocale::system().language() == QLocale::Russian);
#else
	const auto native = true;
#endif
	return QString::fromUtf8(native ? russian : english);
}

void PaintSelected(QPainter &p, QRect rect, bool pill) {
	p.save();
	p.setRenderHint(QPainter::Antialiasing);
	p.setPen(Qt::NoPen);
	p.setBrush(Hover());
	const auto radius = pill ? (rect.height() / 2.) : double(Scaled(14));
	p.drawRoundedRect(rect, radius, radius);
	p.restore();
}

void PaintRow(QPainter &p, QRect rect, const QColor &color) {
	p.save();
	p.setRenderHint(QPainter::Antialiasing);
	p.setPen(Qt::NoPen);
	p.setBrush(color);
	const auto row = RowRect(rect);
	const auto radius = std::min(Scaled(26), row.height() / 2);
	p.drawRoundedRect(row, radius, radius);
	p.restore();
}

void ClipRow(QPainter &p, QRect rect) {
	auto path = QPainterPath();
	const auto row = RowRect(rect);
	const auto radius = std::min(Scaled(26), row.height() / 2);
	path.addRoundedRect(row, radius, radius);
	p.setClipPath(path, Qt::IntersectClip);
}

void RoundWidget(QWidget *widget, int radius) {
	if (!widget || widget->size().isEmpty()) {
		return;
	}
	const auto rect = widget->rect();
	const auto round = std::min(radius, rect.height() / 2);
	const auto key = QRect(rect.topLeft(), rect.size()).adjusted(0, 0, 0, round * 10000);
	if (widget->property("sandRound").toRect() == key) {
		return;
	}
	widget->setProperty("sandRound", key);
	auto path = QPainterPath();
	path.addRoundedRect(rect, round, round);
	widget->setMask(QRegion(path.toFillPolygon().toPolygon()));
}

namespace {

[[nodiscard]] int FormFor(const QString &name) {
	auto hash = 7;
	for (const auto ch : name) {
		hash = (hash * 31 + ch.unicode()) % 1000003;
	}
	return hash % kForms;
}

[[nodiscard]] QImage Picture(int form, int pixels, bool square) {
	// Userpics may be painted from other threads for notifications.
	static auto Mutex = std::mutex();
	static auto Cache = std::map<std::tuple<int, int, bool>, QImage>();
	const auto lock = std::lock_guard(Mutex);
	auto &image = Cache[{ form, pixels, square }];
	if (image.isNull()) {
		// Twice as large and then smaller, the grains stay thin.
		const auto big = pixels * 2;
		image = QImage(big, big, QImage::Format_RGB32);
		image.fill(Qt::black);
		const auto grains = BuildForm(form);
		const auto count = std::min(kGrains, 2600 + pixels * 40);
		const auto step = std::max(kGrains / count, 1);
		const auto light = square ? 2.6f : 1.15f;
		for (auto i = 0; i < kGrains; i += step) {
			const auto &grain = grains[i];
			if (grain.light > 0.f) {
				PutGrain(
					image,
					big / 2.f + grain.x * big * 0.33f,
					big / 2.f + grain.y * big * 0.33f,
					std::min(grain.light * light, square ? 2.f : 1.f));
			}
		}
		image = image.scaled(
			pixels,
			pixels,
			Qt::IgnoreAspectRatio,
			Qt::SmoothTransformation
		).convertToFormat(QImage::Format_ARGB32_Premultiplied);

		// Only the light of the sand is left, inside of the circle.
		const auto half = pixels / 2.f;
		for (auto y = 0; !square && y != pixels; ++y) {
			const auto line = reinterpret_cast<QRgb*>(image.scanLine(y));
			for (auto x = 0; x != pixels; ++x) {
				const auto away = std::hypot(x + 0.5f - half, y + 0.5f - half);
				const auto inside = std::clamp(half - 1.f - away, 0.f, 1.f);
				const auto light = int(qRed(line[x]) * inside);
				line[x] = qRgba(light, light, light, light);
			}
		}
	}
	return image;
}

[[nodiscard]] float Noise(int index, int salt) {
	auto value = quint32(index) * 2654435761u + quint32(salt) * 40503u;
	value ^= value >> 15;
	value *= 2246822519u;
	value ^= value >> 13;
	return (value & 0xFFFFu) / 65535.f;
}

} // namespace

bool PaintUserpic(QPainter &p, QRect rect, const QString &name) {
	if (rect.width() < Scaled(24) || name.isEmpty()) {
		return false;
	}
	PaintForm(p, rect, FormFor(name));
	return true;
}

void PaintForm(QPainter &p, QRect rect, int form) {
	const auto ratio = p.device() ? p.device()->devicePixelRatioF() : 1.;
	const auto pixels = int(std::ceil(rect.width() * ratio));
	auto image = Picture(form, pixels, false);
	if (Fg() != QColor(255, 255, 255)) {
		auto q = QPainter(&image);
		q.setCompositionMode(QPainter::CompositionMode_SourceIn);
		q.fillRect(image.rect(), Fg());
	}
	p.drawImage(rect, image);
}

QImage SquareUserpic(const QString &name, int pixels) {
	auto result = Picture(FormFor(name), pixels, true).convertToFormat(
		QImage::Format_RGB32);
	Tint(result);
	return result;
}

QRect OrbitRect(QRect circle) {
	const auto add = (ProfileSand() >= kProfileFigure)
		? (circle.width() * 19 / 20)
		: (circle.width() * 11 / 20);
	return circle.marginsAdded({ add, add, add, add });
}

namespace {

void PaintAround(
		QPainter &p,
		QWidget *widget,
		QRect circle,
		QRect rect,
		int mode,
		double opacity,
		double fall) {
	const auto ratio = widget->devicePixelRatioF();
	const auto side = int(std::ceil(rect.width() * ratio));
	const auto now = Clock();
	const auto since = widget->property("sandSince");
	if (!since.isValid()) {
		widget->setProperty("sandSince", now);
	}
	// It flies for some seconds, slows down and then it is only a picture:
	// a header that is always painted again loads the whole computer.
	const auto flown = since.isValid() ? (now - since.toLongLong()) : 0;
	const auto length = (mode >= kProfileFigure) ? 5000 : 3500;
	const auto calm = std::clamp((length - flown) / 1800., 0., 1.);
	const auto live = (calm > 0.) && Enabled() && widget->isActiveWindow();
	constexpr auto kMaxStep = qint64(60);
	static auto Shown = 0.;
	static auto Last = qint64(0);
	if (live) {
		// The sand stops together with the window and goes on from there.
		Shown += std::min(now - Last, kMaxStep) * calm;
	}
	Last = now;
	const auto time = float(Shown / 1000.);

	struct Still {
		QImage frame;
		QRect circle;
		QColor from, to;
		int mode = -1;
		double opacity = 0.;
		double fall = 0.;
	};
	static auto Stills = std::map<QWidget*, Still>();
	const auto paint = [&](const QImage &image) {
		p.save();
		p.setCompositionMode((Bg().lightness() < 128)
			? QPainter::CompositionMode_Lighten
			: QPainter::CompositionMode_Darken);
		p.drawImage(rect, image);
		p.restore();
	};
	if (!live) {
		const auto i = Stills.find(widget);
		if (i != end(Stills)
			&& i->second.circle == circle
			&& i->second.frame.width() == side
			&& i->second.from == Bg()
			&& i->second.to == Fg()
			&& i->second.mode == mode
			&& i->second.opacity == opacity
			&& i->second.fall == fall) {
			paint(i->second.frame);
			return;
		}
	}

	auto frame = QImage(side, side, QImage::Format_RGB32);
	frame.fill(Qt::black);
	const auto middle = side / 2.f;
	const auto photoRadius = float(circle.width() * ratio / 2.);
	// The name is right below the photo, the sand fades out above it.
	const auto above = [&](float y) {
		return std::clamp((1.26f - y / photoRadius) * 6.f, 0.f, 1.f);
	};
	if (mode >= kProfileFigure) {
		// The chosen figure turns around the photo like a film.
		const auto kFew = Weak() ? 1300 : 3000;
		const auto grains = BuildForm(
			mode - kProfileFigure,
			time * 0.45f,
			kFew);
		const auto scale = middle * 0.62f;
		for (const auto &grain : grains) {
			const auto away = std::hypot(grain.x, grain.y) * 0.62f;
			PutGrain(
				frame,
				middle + grain.x * scale,
				middle + grain.y * scale,
				grain.light
					* 1.55f
					* std::clamp((1.f - away) * 5.f, 0.f, 1.f)
					* above(grain.y * scale)
					* float(opacity));
		}
	} else {
		const auto radius = float(circle.width() * ratio / 2.);
		const auto count = Weak() ? 800 : 2200;
		for (auto i = 0; i != count; ++i) {
			const auto away = Noise(i, 1);
			const auto spread01 = away * std::sqrt(away);
			const auto distance = 1.06f + spread01 * 0.96f;
			const auto speed = 0.34f / (distance * distance);
			const auto angle = Noise(i, 2) * kTwoPi
				+ time * speed
				+ spread01 * 0.6f * std::sin(time * 0.5f + Noise(i, 3) * kTwoPi);
			const auto breath = 1.f
				+ 0.02f * std::sin(time * 1.3f + Noise(i, 4) * kTwoPi);
			const auto light = (0.2f + 0.8f * Noise(i, 5))
				* (1.f - spread01) * (1.f - spread01)
				* float(opacity);
			const auto x = std::cos(angle) * radius * distance * breath;
			auto y = std::sin(angle) * radius * distance * breath;
			auto left = 1.f;
			if (fall > 0.) {
				// The person left: grains fall down one after another.
				const auto q = std::clamp(
					(float(fall) - Noise(i, 6) * 0.4f) / 0.6f,
					0.f,
					1.f);
				y += q * q * radius * 1.5f;
				left = 1.f - q;
				if (std::hypot(x, y) < radius * 1.03f) {
					continue;
				}
			}
			PutGrain(
				frame,
				side / 2.f + x,
				side / 2.f + y,
				light * left * above(y));
		}
	}
	Tint(frame);
	paint(frame);
	if (!live) {
		if (Stills.size() > 4) {
			Stills.clear();
		}
		Stills[widget] = Still{
			frame,
			circle,
			Bg(),
			Fg(),
			mode,
			opacity,
			fall,
		};
	}
	if (live && !widget->property("sandOrbit").toBool()) {
		widget->setProperty("sandOrbit", true);
		QTimer::singleShot(2 * Frame(), widget, [=] {
			widget->setProperty("sandOrbit", false);
			widget->update(rect);
		});
	}
}

} // namespace

void PaintOrbit(QPainter &p, QWidget *widget, QRect circle, double opacity) {
	if (opacity <= 0. || circle.isEmpty() || !ProfileSand()) {
		return;
	}
	PaintAround(
		p,
		widget,
		circle,
		OrbitRect(circle),
		ProfileSand(),
		opacity,
		0.);
}

void WakeRing(QWidget *widget) {
	widget->setProperty("sandSince", Clock());
}

void PaintRing(QPainter &p, QWidget *widget, QRect circle, double fall) {
	if (fall >= 1. || circle.isEmpty() || !Enabled()) {
		return;
	}
	const auto add = circle.width() * 11 / 20;
	PaintAround(
		p,
		widget,
		circle,
		circle.marginsAdded({ add, add, add, add }),
		1,
		1.,
		fall);
}

namespace {

// One picture made of grains above the whole window.
class Film final : public QWidget {
public:
	Film(QWidget *window, QImage picture, QRect from, QRect to);

protected:
	void paintEvent(QPaintEvent *e) override;

private:
	struct Piece {
		float x = 0.f;
		float y = 0.f;
		QRgb color = 0;
	};

	QImage _picture;
	QRect _from;
	QRect _to;
	QRect _filled; // In pixels of the picture.
	std::vector<Piece> _pieces;
	QElapsedTimer _timer;
	float _cell = 1.f;
	int _duration = 0;
	bool _fly = false;

};

Film::Film(QWidget *window, QImage picture, QRect from, QRect to)
: QWidget(window)
, _picture(std::move(picture))
, _from(from)
, _to(to)
, _fly(!to.isEmpty()) {
	setAttribute(Qt::WA_TransparentForMouseEvents);
	setAttribute(Qt::WA_NoSystemBackground);
	_picture = std::move(_picture).convertToFormat(
		QImage::Format_ARGB32_Premultiplied);
	const auto back = Bg().rgb();
	const auto visible = [&](QRgb value) {
		if (qAlpha(value) < 90) {
			return false;
		}
		return std::abs(qRed(value) - qRed(back))
			+ std::abs(qGreen(value) - qGreen(back))
			+ std::abs(qBlue(value) - qBlue(back)) > 40;
	};
	const auto width = _picture.width(), height = _picture.height();
	auto left = width, top = height, right = -1, bottom = -1;
	auto count = 0;
	for (auto y = 0; y != height; ++y) {
		const auto line = reinterpret_cast<const QRgb*>(
			_picture.constScanLine(y));
		for (auto x = 0; x != width; ++x) {
			if (visible(line[x])) {
				++count;
				left = std::min(left, x);
				right = std::max(right, x);
				top = std::min(top, y);
				bottom = std::max(bottom, y);
			}
		}
	}
	if (!count) {
		return;
	}
	_filled = QRect(QPoint(left, top), QPoint(right, bottom));
	const auto limit = Weak() ? 4000 : 16000;
	const auto step = std::max(
		int(std::ceil(std::sqrt(count / float(limit)))),
		1);
	_cell = float(step);
	_pieces.reserve(limit + limit / 4);
	for (auto y = top; y <= bottom; y += step) {
		const auto line = reinterpret_cast<const QRgb*>(
			_picture.constScanLine(y));
		for (auto x = left; x <= right; x += step) {
			if (visible(line[x])) {
				_pieces.push_back({ float(x), float(y), line[x] });
			}
		}
	}
	const auto far1 = Scaled(240), up = Scaled(80), low = Scaled(60);
	const auto area = _fly
		? _from.united(_to).marginsAdded({ up, up, up, up })
		: _from.marginsAdded({ 0, up, far1, low });
	setGeometry(area.intersected(window->rect()));
	_duration = _fly ? 640 : 950;
	_timer.start();
	show();
	raise();
}

void Film::paintEvent(QPaintEvent *) {
	const auto progress = Progress(_timer, _duration);
	if (_pieces.empty() || progress >= 1.f) {
		hide();
		deleteLater();
		return;
	}
	auto p = QPainter(this);
	const auto ratio = float(devicePixelRatioF());
	const auto shift = _from.topLeft() - pos();
	const auto scale = _picture.width()
		? (_from.width() * ratio / _picture.width())
		: 1.f;
	const auto w = int(std::ceil(width() * ratio));
	const auto h = int(std::ceil(height() * ratio));
	auto frame = QImage(w, h, QImage::Format_ARGB32_Premultiplied);
	frame.fill(Qt::transparent);
	const auto put = [&](float x, float y, float size, QRgb color, float a) {
		const auto x1 = std::max(int(x), 0), y1 = std::max(int(y), 0);
		const auto side = std::max(int(std::lround(size)), 1);
		const auto x2 = std::min(int(x) + side, w);
		const auto y2 = std::min(int(y) + side, h);
		const auto alpha = std::clamp(int(a * 256.f), 0, 256);
		const auto value = qRgba(
			qRed(color) * alpha / 256,
			qGreen(color) * alpha / 256,
			qBlue(color) * alpha / 256,
			qAlpha(color) * alpha / 256);
		for (auto row = y1; row < y2; ++row) {
			const auto line = reinterpret_cast<QRgb*>(frame.scanLine(row));
			for (auto i = x1; i < x2; ++i) {
				line[i] = value;
			}
		}
	};
	const auto left = shift.x() * ratio, top = shift.y() * ratio;
	const auto tiny = std::max(1.f, 1.2f * ratio);
	if (_fly) {
		const auto tox = (_to.x() - x()) * ratio;
		const auto toy = (_to.y() - y()) * ratio;
		const auto tow = std::min(
			_to.width() * ratio,
			_filled.width() * scale * 0.8f);
		const auto toh = _to.height() * ratio;
		for (auto i = 0; i != int(_pieces.size()); ++i) {
			const auto &piece = _pieces[i];
			const auto t = std::clamp(
				(progress - Noise(i, 1) * 0.3f) / 0.7f,
				0.f,
				1.f);
			const auto e = t * t * (3.f - 2.f * t);
			const auto wave = std::sin(e * 3.14159f);
			const auto u = (piece.x - _filled.x()) / _filled.width();
			const auto v = (piece.y - _filled.y()) / _filled.height();
			const auto x1 = left + piece.x * scale;
			const auto y1 = top + piece.y * scale;
			const auto x2 = tox + u * tow;
			const auto y2 = toy + (0.25f + v * 0.5f) * toh;
			put(
				x1 + (x2 - x1) * e + wave * (Noise(i, 2) - 0.5f) * 90 * ratio,
				y1 + (y2 - y1) * e + wave * (Noise(i, 3) - 0.5f) * 60 * ratio,
				_cell * scale + (tiny - _cell * scale) * std::min(t * 3, 1.f),
				piece.color,
				1.f - e * e * e);
		}
	} else {
		// The right side goes first, the rest is still sharp.
		const auto sharp = 1.f - progress * 2.f;
		const auto cut = _filled.x() + int(_filled.width() * sharp);
		if (sharp > 0.f) {
			p.drawImage(
				QRectF(
					shift.x(),
					shift.y(),
					cut * scale / ratio,
					_from.height()),
				_picture,
				QRectF(0, 0, cut, _picture.height()));
		}
		for (auto i = 0; i != int(_pieces.size()); ++i) {
			const auto &piece = _pieces[i];
			if (piece.x < cut) {
				continue;
			}
			const auto u = (piece.x - _filled.x()) / _filled.width();
			const auto t = std::clamp(
				(progress - (1.f - u) * 0.5f - Noise(i, 1) * 0.12f) / 0.38f,
				0.f,
				1.f);
			if (t >= 1.f) {
				continue;
			}
			const auto e = t * t;
			const auto a = Noise(i, 2), b = Noise(i, 3);
			put(
				left + piece.x * scale + ratio
					* (e * (60 + a * 170) + std::sin(t * 5 + b * 6) * 9 * t),
				top + piece.y * scale + ratio
					* ((b - 0.62f) * 120 * e + std::sin(t * 6 + a * 6) * 8 * t),
				_cell * scale
					+ (tiny - _cell * scale) * std::min(t * 4, 1.f),
				piece.color,
				1.f - e);
		}
	}
	p.drawImage(QRectF(rect()), frame);
	QTimer::singleShot(Frame(), this, [=] { update(); });
}

} // namespace

void Blow(QWidget *window, QImage picture, QRect rect) {
	if (window && Enabled() && !picture.isNull() && !rect.isEmpty()) {
		new Film(window, std::move(picture), rect, QRect());
	}
}

void Fly(QWidget *window, QImage picture, QRect from, QRect to) {
	if (window && Enabled() && !picture.isNull() && !from.isEmpty()) {
		new Film(window, std::move(picture), from, to);
	}
}

void PaintCrumble(
		QPainter &p,
		const QImage &photo,
		QRect circle,
		QRect full,
		double progress) {
	if (photo.isNull() || full.isEmpty()) {
		return;
	}
	constexpr auto kSide = 96;
	static auto Key = qint64(0);
	static auto Small = QImage();
	if (Key != photo.cacheKey()) {
		Key = photo.cacheKey();
		Small = photo.scaled(
			kSide,
			kSide,
			Qt::IgnoreAspectRatio,
			Qt::SmoothTransformation
		).convertToFormat(QImage::Format_RGB32);

		// Thin lines of a figure would be too dark after the scaling.
		auto brightest = 1;
		for (auto y = 0; y != kSide; ++y) {
			const auto line = reinterpret_cast<const QRgb*>(
				Small.constScanLine(y));
			for (auto x = 0; x != kSide; ++x) {
				brightest = std::max(brightest, qGray(line[x]));
			}
		}
		const auto gain = std::min(170.f / brightest * 1.6f, 7.f);
		for (auto y = 0; gain > 1.7f && y != kSide; ++y) {
			const auto line = reinterpret_cast<QRgb*>(Small.scanLine(y));
			for (auto x = 0; x != kSide; ++x) {
				const auto up = [&](int value) {
					return std::min(int(value * gain), 255);
				};
				line[x] = qRgb(
					up(qRed(line[x])),
					up(qGreen(line[x])),
					up(qBlue(line[x])));
			}
		}
	}
	const auto ratio = float(p.device()
		? p.device()->devicePixelRatioF()
		: 1.);
	const auto width = int(std::ceil(full.width() * ratio));
	const auto height = int(std::ceil(full.height() * ratio));
	auto frame = QImage(width, height, QImage::Format_ARGB32_Premultiplied);
	frame.fill(Qt::transparent);
	const auto large = float(std::max(full.width(), full.height())) * ratio;
	const auto smallSide = circle.width() * ratio;
	const auto left = (circle.x() - full.x()) * ratio;
	const auto top = (circle.y() - full.y()) * ratio;
	const auto amplitude = large * 0.13f;
	for (auto y = 0; y != kSide; ++y) {
		const auto line = reinterpret_cast<const QRgb*>(Small.constScanLine(y));
		for (auto x = 0; x != kSide; ++x) {
			const auto index = y * kSide + x;
			const auto u = (x + 0.5f) / kSide, v = (y + 0.5f) / kSide;
			const auto away = std::hypot(u - 0.5f, v - 0.5f);
			const auto delay = 0.24f * Noise(index, 1) + 0.14f * away;
			const auto t = std::clamp(
				(float(progress) * 1.34f - delay) / 1.f,
				0.f,
				1.f);
			const auto e = t * t * (3.f - 2.f * t);
			const auto wave = std::sin(e * kTwoPi / 2.f);
			const auto alpha = (away <= 0.5f)
				? 1.f
				: std::clamp(e * 2.f - 0.4f, 0.f, 1.f);
			if (alpha <= 0.f) {
				continue;
			}
			const auto angle = Noise(index, 2) * kTwoPi + e * 2.4f;
			const auto swing = wave * amplitude * (0.3f + Noise(index, 3));
			const auto fromx = left + u * smallSide, fromy = top + v * smallSide;
			const auto tox = width / 2.f + (u - 0.5f) * large;
			const auto toy = height / 2.f + (v - 0.5f) * large;
			const auto cx = fromx + (tox - fromx) * e + std::cos(angle) * swing;
			const auto cy = fromy + (toy - fromy) * e + std::sin(angle) * swing;
			const auto cell = (smallSide + (large - smallSide) * e) / kSide;
			const auto size = std::max(cell * (1.f - 0.62f * wave), ratio);
			const auto x1 = std::max(int(std::floor(cx - size / 2.f)), 0);
			const auto y1 = std::max(int(std::floor(cy - size / 2.f)), 0);
			const auto x2 = std::min(
				int(std::ceil(cx + size / 2.f)),
				width);
			const auto y2 = std::min(
				int(std::ceil(cy + size / 2.f)),
				height);
			if (x1 >= x2 || y1 >= y2) {
				continue;
			}
			// Bright grains stay visible in flight, dark ones melt.
			const auto color = line[x];
			const auto bright = qGray(color) / 255.f;
			const auto shown = alpha * (1.f - wave * 0.75f * (1.f - bright));
			const auto value = qPremultiply(qRgba(
				qRed(color),
				qGreen(color),
				qBlue(color),
				int(255 * shown)));
			for (auto row = y1; row != y2; ++row) {
				const auto to = reinterpret_cast<QRgb*>(frame.scanLine(row));
				std::fill(to + x1, to + x2, value);
			}
		}
	}
	p.drawImage(full, frame);
}

} // namespace Ui::Sand
