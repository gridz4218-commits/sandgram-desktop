/*
Sandgram: sand effects for a fork of Telegram Desktop.
License: GPL-3.0-or-later with OpenSSL exception, same as Telegram Desktop.
*/
#include "ui/effects/sand.h"

#ifndef SAND_TEST
#include "lang/lang_keys.h"
#include "ui/abstract_button.h"
#include "ui/power_saving.h"
#include "ui/style/style_core_scale.h"
#else
#include <QtWidgets/QAbstractButton>
#endif

#include <QtCore/QCoreApplication>
#include <QtCore/QElapsedTimer>
#include <QtCore/QPointer>
#include <QtCore/QRandomGenerator>
#include <QtCore/QSettings>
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
#include <cmath>
#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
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

// Every form is built from the same random stream, so a grain keeps its
// identity when one form flows into another.
[[nodiscard]] std::vector<Grain> BuildForm(int form) {
	auto random = QRandomGenerator(quint32(977 + form));
	const auto r = [&] { return float(random.generateDouble()); };
	const auto spread = [&] { return (r() + r() + r() - 1.5f) / 1.5f; };
	auto result = std::vector<Grain>(kGrains);
	for (auto &grain : result) {
		const auto a = r() * kTwoPi;
		const auto k = r();
		auto x = 0.f, y = 0.f, z = 0.f;
		auto flat = false;
		auto hidden = false;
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
		}
		auto depth = 1.f;
		if (!flat) {
			const auto c = std::cos(tilt), s = std::sin(tilt);
			const auto ny = y * c + z * s;
			const auto nz = z * c - y * s;
			depth = 3.4f / (3.4f - nz);
			x *= depth;
			y = ny * depth;
		}
		constexpr auto kTurn = 0.16f;
		const auto c = std::cos(kTurn), s = std::sin(kTurn);
		grain.x = x * c - y * s;
		grain.y = x * s + y * c;
		grain.light = hidden
			? 0.f
			: (0.22f + 0.5f * r()) * std::clamp(depth, 0.6f, 1.25f);
	}
	return result;
}

[[nodiscard]] const std::vector<Grain> &Form(int form) {
	static auto Forms = std::map<int, std::vector<Grain>>();
	const auto i = Forms.find(form);
	return (i != end(Forms))
		? i->second
		: Forms.emplace(form, BuildForm(form)).first->second;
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
	const auto dim = large ? 1.35f : 0.9f;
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
	const auto interactive = Enabled() && InteractiveSand();
	const auto usePointer = interactive && scene.hasPointer;
	const auto pxMouse = float(scene.pointer.x() * ratio);
	const auto pyMouse = float(scene.pointer.y() * ratio);
	const auto mouseRadius = std::clamp(
		std::min(w, h) * 0.22f,
		72.f * float(ratio),
		130.f * float(ratio));
	scene.reach = mouseRadius / float(ratio) + 34.f;
	const auto scrollShift = interactive ? scene.scrollOffset : 0.f;
	for (auto i = 0; i != kGrains; ++i) {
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
		p.setBrush(QColor(255, 255, 255, int(230 * piece.light * (1.f - t))));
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
};

TypingSpark::TypingSpark(QWidget *window, QPoint center) : QWidget(window) {
	constexpr auto kRadius = 38;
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
	const auto count = 16 + int(r() * 8);
	_pieces.reserve(count);
	const auto origin = QPointF(kRadius, kRadius);
	for (auto i = 0; i != count; ++i) {
		const auto angle = -3.14159 * 0.95 + r() * 3.14159 * 0.9;
		const auto speed = 8. + r() * r() * 26.;
		_pieces.push_back({
			origin + QPointF((r() - 0.5) * 4., (r() - 0.5) * 8.),
			origin + QPointF(
				std::cos(angle) * speed,
				std::sin(angle) * speed - 6.),
			float(0.55 + r() * 0.45),
			float(0.9 + r() * 0.9),
		});
	}
	_time.start();
	_timer.setInterval(kFrameMs);
	_timer.callOnTimeout(this, [this] {
		if (_time.elapsed() >= 380) {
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
	const auto t = Progress(_time, 380);
	const auto way = 1.f - (1.f - t) * (1.f - t);
	auto p = QPainter(this);
	p.setRenderHint(QPainter::Antialiasing);
	p.setPen(Qt::NoPen);
	for (const auto &piece : _pieces) {
		p.setBrush(QColor(255, 255, 255, int(240 * piece.light * (1.f - t))));
		const auto pos = piece.from + (piece.to - piece.from) * way;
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
		const auto small = std::abs(widget->width() - widget->height()) < 4;
		new Burst(
			window,
			QRect(widget->mapTo(window, QPoint()), widget->size()),
			small);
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
		const auto scene = targetScene(hitReceiver(object, e->globalPosition().toPoint()));
		if (!scene) {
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
		if (e->text().isEmpty() && e->key() != Qt::Key_Backspace) {
			return;
		}
		if (_lastSpark.isValid() && _lastSpark.elapsed() < 28) {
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

void Start() {
	static auto Started = false;
	if (Started || !QCoreApplication::instance()) {
		return;
	}
	Started = true;
	const auto application = QCoreApplication::instance();
	application->installEventFilter(new Watcher(application));
}

void PaintBackground(
		QPainter &p,
		QWidget *widget,
		QSize fill,
		QRect clip,
		quint64 chat) {
	p.fillRect(clip, Qt::black);
	if (fill.isEmpty()) {
		return;
	}
	auto &scene = SceneFor(widget);
	const auto forced = ForcedForm();
	const auto targetForm = (forced >= 0 && forced < kForms)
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
		Render(scene, fill, ratio);
		scene.dirty = moving;
		if (moving) {
			// Weak computers get less frames instead of a lag.
			const auto now = Clock();
			const auto passed = now - std::exchange(scene.painted, now);
			if (passed < 200) {
				scene.interval = (passed > 40)
					? std::min(scene.interval + 4, 40)
					: std::max(scene.interval - 1, kFrameMs);
			}
		}
	}
	p.setClipRect(clip, Qt::IntersectClip);
	p.drawImage(0, 0, scene.cache);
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
			kForms - 1);
	}
	return value;
}

bool &InteractiveSandState() {
	static bool loaded = false;
	static bool value = true;
	if (!loaded) {
		loaded = true;
		value = QSettings(QStringLiteral("woyd"), QStringLiteral("Sandgram"))
			.value(QStringLiteral("interactiveSand"), true)
			.toBool();
	}
	return value;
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
	const auto clamped = std::clamp(form, -1, kForms - 1);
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
	case 0: return QStringLiteral("Чёрная дыра");
	case 1: return QStringLiteral("Галактика");
	case 2: return QStringLiteral("Планета");
	case 3: return QStringLiteral("Цветок");
	case 4: return QStringLiteral("Кольцо");
	case 5: return QStringLiteral("Воронка");
	case 6: return QStringLiteral("Узел");
	case 7: return QStringLiteral("Затмение");
	default: return QStringLiteral("Авто (по чату)");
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

const auto kPanelBg = QColor(0x1c, 0x1c, 0x1e);
const auto kRailBg = QColor(0x19, 0x19, 0x1b);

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
		auto gradient = QLinearGradient(0, 0, 0, height());
		gradient.setColorAt(0., QColor(0, 0, 0, 255));
		gradient.setColorAt(0.35, QColor(0, 0, 0, 170));
		gradient.setColorAt(1., QColor(0, 0, 0, 0));
		QPainter(this).fillRect(rect(), gradient);
	}

};

} // namespace

int Gap() {
	return Scaled(8);
}

void PaintPanel(QPainter &p, QRect rect, const QColor &color, int radius) {
	const auto round = radius ? radius : (rect.height() / 2.);
	p.save();
	p.setRenderHint(QPainter::Antialiasing);
	p.setPen(Qt::NoPen);
	p.setBrush(color);
	p.drawRoundedRect(rect, round, round);
	p.restore();
}

void PaintPill(QPainter &p, QRect rect, int radius) {
	PaintPanel(p, rect, kPanelBg, radius);
}

void PaintCircle(QPainter &p, QRect rect, const QColor &color) {
	const auto size = std::min(rect.width(), rect.height());
	auto circle = QRect(0, 0, size, size);
	circle.moveCenter(rect.center());
	PaintPanel(p, circle, color);
}

void PaintCircle(QPainter &p, QRect rect) {
	PaintCircle(p, rect, kPanelBg);
}

void PaintRail(QPainter &p, QRect rect) {
	PaintPanel(p, rect, kRailBg, rect.width() / 2);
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

void Fade(QWidget *scroll) {
	if (!scroll) {
		return;
	}
	auto fade = scroll->findChild<QWidget*>(
		QStringLiteral("sandFade"),
		Qt::FindDirectChildrenOnly);
	if (!fade) {
		fade = new FadeWidget(scroll);
		fade->show();
	}
	fade->setGeometry(0, 0, scroll->width(), Scaled(28));
	fade->raise();
}

QString Word(const char *english, const char *russian) {
#ifndef SAND_TEST
	const auto native = Lang::Id().startsWith(QLatin1String("ru"));
#else
	const auto native = true;
#endif
	return QString::fromUtf8(native ? russian : english);
}

void PaintSelected(QPainter &p, QRect rect, bool pill) {
	p.save();
	p.setRenderHint(QPainter::Antialiasing);
	p.setPen(Qt::NoPen);
	p.setBrush(QColor(0x3a, 0x3a, 0x3e));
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

bool PaintUserpic(QPainter &p, QRect rect, const QString &name) {
	if (rect.width() < Scaled(24) || name.isEmpty()) {
		return false;
	}
	const auto ratio = p.device() ? p.device()->devicePixelRatioF() : 1.;
	auto hash = 7;
	for (const auto ch : name) {
		hash = (hash * 31 + ch.unicode()) % 1000003;
	}
	const auto form = hash % kForms;
	const auto pixels = int(std::ceil(rect.width() * ratio));

	// Userpics may be painted from other threads for notifications.
	static auto Mutex = std::mutex();
	static auto Cache = std::map<std::pair<int, int>, QImage>();
	const auto lock = std::lock_guard(Mutex);
	auto &image = Cache[{ form, pixels }];
	if (image.isNull()) {
		// Twice as large and then smaller, the grains stay thin.
		const auto big = pixels * 2;
		image = QImage(big, big, QImage::Format_RGB32);
		image.fill(Qt::black);
		const auto grains = BuildForm(form);
		const auto count = std::min(kGrains, 2600 + pixels * 40);
		const auto step = std::max(kGrains / count, 1);
		for (auto i = 0; i < kGrains; i += step) {
			const auto &grain = grains[i];
			if (grain.light > 0.f) {
				PutGrain(
					image,
					big / 2.f + grain.x * big * 0.33f,
					big / 2.f + grain.y * big * 0.33f,
					std::min(grain.light * 1.15f, 1.f));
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
		for (auto y = 0; y != pixels; ++y) {
			const auto line = reinterpret_cast<QRgb*>(image.scanLine(y));
			for (auto x = 0; x != pixels; ++x) {
				const auto away = std::hypot(x + 0.5f - half, y + 0.5f - half);
				const auto inside = std::clamp(half - 1.f - away, 0.f, 1.f);
				const auto light = int(qRed(line[x]) * inside);
				line[x] = qRgba(light, light, light, light);
			}
		}
	}
	p.drawImage(rect, image);
	return true;
}

} // namespace Ui::Sand
