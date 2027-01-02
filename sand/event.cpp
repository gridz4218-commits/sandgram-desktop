/*
Sandgram: something is coming. By woyd (@alacud).
License: GPL-3.0-or-later with OpenSSL exception, same as Telegram Desktop.
*/
#include "ui/effects/sand_event.h"

#include "ui/abstract_button.h"
#include "ui/effects/sand.h"
#include "ui/effects/sand_event_data.h"
#include "ui/effects/sand_liquid.h"

#include <QtCore/QElapsedTimer>
#include <QtCore/QEvent>
#include <QtCore/QRandomGenerator>
#include <QtCore/QTimer>
#include <QtGui/QImage>
#include <QtGui/QKeyEvent>
#include <QtGui/QMouseEvent>
#include <QtGui/QPainter>
#include <QtGui/QPainterPath>
#include <QtWidgets/QWidget>

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace SandEvent {
namespace {

constexpr auto kPi = 3.14159265358979;
constexpr auto kPhases = 64;
constexpr auto kIn = 260.;
constexpr auto kOut = 280.;

[[nodiscard]] double Smooth(double value) {
	value = std::clamp(value, 0., 1.);
	return value * value * (3. - 2. * value);
}

[[nodiscard]] const QImage &Figure() {
	static const auto Result = QImage::fromData(
		kSandEventData,
		int(sizeof(kSandEventData)),
		"WEBP").convertToFormat(QImage::Format_RGB32);
	return Result;
}

class Window final : public QWidget {
public:
	explicit Window(QWidget *body) : QWidget(body) {
		setObjectName(QStringLiteral("sandEvent"));
		setGeometry(body->rect());
		setFocusPolicy(Qt::StrongFocus);
		setCursor(Qt::PointingHandCursor);
		setMouseTracking(true);
		body->installEventFilter(this);
		_clock.start();
		connect(&_timer, &QTimer::timeout, this, [=] {
			if (_closing && _clock.elapsed() - _closed > kOut) {
				_timer.stop();
				hide();
				deleteLater();
				return;
			}
			update();
		});
		_timer.start(16);
	}

protected:
	bool eventFilter(QObject *object, QEvent *e) override {
		if (object == parentWidget() && e->type() == QEvent::Resize) {
			setGeometry(parentWidget()->rect());
		}
		return QWidget::eventFilter(object, e);
	}
	void mousePressEvent(QMouseEvent *e) override {
		e->accept();
	}
	void mouseReleaseEvent(QMouseEvent *e) override {
		close();
	}
	void mouseMoveEvent(QMouseEvent *e) override {
		_mouse = e->pos();
	}
	void leaveEvent(QEvent *e) override {
		_mouse = QPointF(-10000., -10000.);
	}
	void wheelEvent(QWheelEvent *e) override {
		e->accept();
	}
	void keyPressEvent(QKeyEvent *e) override {
		if (e->key() == Qt::Key_Escape
			|| e->key() == Qt::Key_Return
			|| e->key() == Qt::Key_Space) {
			close();
		}
		e->accept();
	}
	void paintEvent(QPaintEvent *e) override {
		const auto ratio = devicePixelRatioF();
		const auto real = QSize(
			std::max(int(width() * ratio), 1),
			std::max(int(height() * ratio), 1));
		if (_layer.size() != real) {
			_layer = QImage(real, QImage::Format_RGB32);
			_layer.setDevicePixelRatio(1.);
			prepare(real);
		}
		const auto time = double(_clock.elapsed());
		const auto away = _closing ? Smooth((time - _closed) / kOut) : 0.;
		_layer.fill(Qt::black);
		const auto line = _layer.bytesPerLine() / int(sizeof(QRgb));
		const auto bits = reinterpret_cast<QRgb*>(_layer.bits());
		const auto side = std::max(int(std::lround(ratio)), 1);
		const auto mouse = _mouse * ratio;
		const auto reach = real.height() * .1;
		const auto ready = (time > 1360.) && !_closing;
		auto sway = std::array<double, kPhases>();
		auto glint = std::array<double, kPhases>();
		for (auto i = 0; i != kPhases; ++i) {
			const auto phase = i * 2. * kPi / kPhases;
			sway[i] = std::sin(time * .0012 + phase) * ratio * .6;
			glint[i] = 255. * (.76 + .24 * std::sin(time * .002 + phase * 3.));
		}
		for (auto &grain : _grains) {
			// They only settle in their places, from the feet to the head.
			const auto come = ready ? 1. : Smooth(
				(time - (1. - grain.y / real.height()) * 260. - grain.lucky * 260.)
				/ 820.);
			if (come <= 0.) {
				continue;
			}
			const auto loose = (1. - come) * 34. * ratio * (.35 + grain.drift);
			auto x = grain.x
				+ grain.turnX * loose
				+ sway[grain.phase];
			auto y = grain.y
				+ grain.turnY * loose
				- away * 26. * ratio * grain.drift;
			const auto dx = x - mouse.x();
			const auto dy = y - mouse.y();
			auto pushX = 0.;
			auto pushY = 0.;
			const auto square = dx * dx + dy * dy;
			if (square < reach * reach && square > 1.) {
				const auto length = std::sqrt(square);
				const auto push = (1. - length / reach) * reach * .7;
				pushX = dx / length * push;
				pushY = dy / length * push;
			}
			grain.pushX += (pushX - grain.pushX) * .16;
			grain.pushY += (pushY - grain.pushY) * .16;
			x += grain.pushX;
			y += grain.pushY;
			const auto left = int(x);
			const auto top = int(y);
			if (x < 0.
				|| y < 0.
				|| left + side > real.width()
				|| top + side > real.height()) {
				continue;
			}
			const auto value = std::clamp(
				int(glint[grain.phase] * grain.light * come),
				0,
				255);
			for (auto row = top; row != top + side; ++row) {
				for (auto column = left; column != left + side; ++column) {
					auto &pixel = bits[row * line + column];
					if (qRed(pixel) < value) {
						pixel = qRgb(value, value, value);
					}
				}
			}
		}
		auto p = QPainter(this);
		p.setOpacity(Smooth(time / kIn) * (1. - away));
		Liquid::Photo(p, rect(), 0.);
		_layer.setDevicePixelRatio(ratio);
		p.drawImage(0, 0, _layer);
		_layer.setDevicePixelRatio(1.);
	}

private:
	struct Grain {
		double x = 0.;
		double y = 0.;
		double light = 0.;
		double turnX = 0.;
		double turnY = 0.;
		double lucky = 0.;
		double drift = 0.;
		double pushX = 0.;
		double pushY = 0.;
		int phase = 0;
	};

	void close() {
		if (!_closing) {
			_closing = true;
			_closed = double(_clock.elapsed());
		}
	}
	void prepare(QSize size) {
		_grains.clear();
		auto picture = QImage(size, QImage::Format_RGB32);
		picture.fill(Qt::black);
		{
			auto p = QPainter(&picture);
			p.setRenderHint(QPainter::SmoothPixmapTransform);
			p.setRenderHint(QPainter::TextAntialiasing);
			const auto &figure = Figure();
			const auto high = size.height() * .76;
			if (!figure.isNull()) {
				const auto wide = high * figure.width() / figure.height();
				p.drawImage(
					QRectF((size.width() - wide) / 2., size.height() * .05, wide, high),
					figure);
			}
			auto font = this->font();
			font.setPixelSize(std::max(int(size.height() * .062), 14));
			font.setWeight(QFont::Bold);
			font.setLetterSpacing(
				QFont::AbsoluteSpacing,
				size.height() * .006);
			p.setFont(font);
			p.setPen(Qt::white);
			p.drawText(
				QRectF(0., size.height() * .84, size.width(), size.height() * .1),
				Qt::AlignCenter,
				QStringLiteral("coming soon"));
		}
		const auto total = std::clamp(
			int(size.width() * double(size.height()) / 26.),
			9000,
			26000);
		_grains.reserve(total);
		auto random = QRandomGenerator(27);
		const auto next = [&] { return random.generateDouble(); };
		const auto from = size.width() / 2. - size.height() * .34;
		for (auto i = 0; i != total * 50; ++i) {
			const auto x = from + next() * size.height() * .68;
			const auto y = next() * size.height();
			if (x < 0. || x >= size.width() || y >= size.height()) {
				continue;
			}
			const auto light = qRed(picture.pixel(int(x), int(y))) / 255.;
			if (next() >= light) {
				continue;
			}
			const auto turn = next() * 2. * kPi;
			_grains.push_back({
				.x = x,
				.y = y,
				.light = std::min(.28 + light * .9, 1.),
				.turnX = std::cos(turn),
				.turnY = std::sin(turn),
				.lucky = next(),
				.drift = next(),
				.phase = int(next() * kPhases) % kPhases,
			});
			if (int(_grains.size()) == total) {
				break;
			}
		}
	}

	std::vector<Grain> _grains;
	QImage _layer;
	QTimer _timer;
	QElapsedTimer _clock;
	QPointF _mouse = QPointF(-10000., -10000.);
	double _closed = 0.;
	bool _closing = false;

};

class Button final : public Ui::AbstractButton {
public:
	Button(QWidget *parent, std::function<QWidget*()> body)
	: AbstractButton(parent) {
		setAccessibleName(QStringLiteral("coming soon"));
		setClickedCallback([=] {
			if (const auto widget = body()) {
				Show(widget);
			}
		});
	}

protected:
	void paintEvent(QPaintEvent *e) override {
		auto p = QPainter(this);
		p.setRenderHint(QPainter::Antialiasing);
		const auto side = std::min(width(), height()) * .56;
		p.translate(width() / 2., height() / 2.);
		p.scale(side / 24., side / 24.);
		p.translate(-12., -12.);

		// A hood, there is only light inside.
		auto hood = QPainterPath();
		hood.moveTo(12., 1.8);
		hood.cubicTo(17.6, 3.4, 20.4, 8.6, 19.6, 14.2);
		hood.cubicTo(20.8, 16.4, 21.8, 18.8, 22., 21.6);
		hood.lineTo(2., 21.6);
		hood.cubicTo(2.2, 18.8, 3.2, 16.4, 4.4, 14.2);
		hood.cubicTo(3.6, 8.6, 6.4, 3.4, 12., 1.8);
		hood.closeSubpath();
		auto face = QPainterPath();
		face.moveTo(12., 18.4);
		face.cubicTo(8.4, 14.6, 7.4, 12.4, 7.4, 10.4);
		face.cubicTo(7.4, 7.6, 9.4, 5.9, 12., 5.9);
		face.cubicTo(14.6, 5.9, 16.6, 7.6, 16.6, 10.4);
		face.cubicTo(16.6, 12.4, 15.6, 14.6, 12., 18.4);
		face.closeSubpath();
		const auto over = isOver() || isDown();
		p.setPen(QPen(
			over ? Ui::Sand::Fg() : Ui::Sand::Sub(),
			1.8,
			Qt::SolidLine,
			Qt::RoundCap,
			Qt::RoundJoin));
		p.setBrush(Qt::NoBrush);
		p.drawPath(hood);
		p.setPen(Qt::NoPen);
		p.setBrush(Ui::Sand::Fg());
		p.drawPath(face);
	}
	void onStateChanged(State was, StateChangeSource source) override {
		update();
	}

};

} // namespace

Ui::AbstractButton *CreateButton(
		QWidget *parent,
		std::function<QWidget*()> body) {
	if (!qEnvironmentVariableIsEmpty("SANDGRAM_DEMO")) {
		return nullptr;
	}
	const auto result = new Button(parent, std::move(body));
	result->resize(44, 50);
	return result;
}

void Show(QWidget *body) {
	if (body->findChild<QWidget*>(
			QStringLiteral("sandEvent"),
			Qt::FindDirectChildrenOnly)) {
		return;
	}
	const auto window = new Window(body);
	window->show();
	window->raise();
	window->setFocus();
}

} // namespace SandEvent
