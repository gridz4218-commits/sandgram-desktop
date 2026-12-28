"""0.14 and 0.15: less painting, the photo with badges, gifts in the light theme."""
import os
import shutil


def apply(root, S, edit):
    here = os.path.dirname(os.path.abspath(__file__))
    for name in ('keyboard.h', 'keyboard.cpp'):
        shutil.copy(os.path.join(here, name), S('ui/effects/sand_' + name))
    edit(os.path.join(root, 'CMakeLists.txt'),
        ('    ui/effects/sand_marks.cpp\n', '    ui/effects/sand_keyboard.cpp\n    ui/effects/sand_keyboard.h\n    ui/effects/sand_marks.cpp\n'))
    # Who takes the processor, only with a variable for the measurements.
    edit(S('core/sandbox.cpp'),
        ('#include "core/sandbox.h"\n', '#include "core/sandbox.h"\n\n#include "ui/effects/sand_over.h"\n'),
        ('		return QApplication::notify(receiver, e);\n	}\n	if (e->type() == QEvent::ApplicationDeactivate\n', '		return QApplication::notify(receiver, e);\n	}\n	const auto cost = SandOver::Cost(receiver, int(e->type()));\n	if (e->type() == QEvent::ApplicationDeactivate\n'))
    # No snow over the settings and the boxes.
    edit(S('mainwindow.cpp'),
        ('#include "mainwindow.h"\n', '#include "mainwindow.h"\n\n#include "ui/effects/sand_over.h"\n'),
        ('	_layerShown = true;\n', '	SandOver::Cover(_layer.get());\n	_layerShown = true;\n'))
    # "typing..." and "connecting..." repaint one line, not the whole header
    # with all the messages below it.
    edit(S('history/view/history_view_top_bar_widget.h'),
        ('	void connectingAnimationCallback();\n', '	void connectingAnimationCallback();\n	void sandUpdateStatus();\n	QRect _sandStatus;\n'))
    edit(S('history/view/history_view_top_bar_widget.cpp'),
        ('''			return (update.thread == _activeChat.key.thread());
		}) | rpl::on_next([=] {
			update();
''', '''			return (update.thread == _activeChat.key.thread());
		}) | rpl::on_next([=] {
			sandUpdateStatus();
'''),
        ('''		updateConnectingState();
		update();
	}
}
''', '''		updateConnectingState();
		sandUpdateStatus();
	}
}

void TopBarWidget::sandUpdateStatus() {
	if (sandBig() && !_sandStatus.isEmpty()) {
		update(_sandStatus);
	} else {
		update();
	}
}
'''),
        ('	const auto left = center - statusWidth / 2;\n	const auto top = nameTop + font->height + style::ConvertScale(1);\n', '''	const auto left = center - statusWidth / 2;
	const auto top = nameTop + font->height + style::ConvertScale(1);
	_sandStatus = QRect(
		center - available / 2 - style::ConvertScale(8),
		top - style::ConvertScale(2),
		available + style::ConvertScale(16),
		tinyFont->height + style::ConvertScale(4));
'''))
    # The badges stay near the name while the photo is opened.
    edit(S('info/profile/info_profile_top_bar.cpp'),
        ('	if (!_sandMarksPlace.isEmpty() && !_sandOpen) {\n', '	if (!_sandMarksPlace.isEmpty()) {\n'),
        # On white the color goes down as a whole, without a dirty ring.
        ('		const auto edge = gift.edgeColor;\n', '''		const auto edge = gift.edgeColor;
		if (black.lightness() > 128) {
			auto down = QLinearGradient(0, 0, 0, high);
			down.setColorAt(0., gift.centerColor);
			down.setColorAt(0.62, edge);
			down.setColorAt(1., Ui::BlendColors(edge, black, 0.35));
			q.fillRect(0, 0, width(), high, down);
		} else {
'''),
        ('		q.fillRect(0, 0, width(), high, gradient);\n', '		q.fillRect(0, 0, width(), high, gradient);\n		}\n'))
    # The gifts stand from both sides of the photo.
    edit(S('info/profile/info_profile_top_bar.style'),
        ('infoProfileTopBarGiftSize: 20px;\n', 'infoProfileTopBarGiftSize: 28px;\n'))
    edit(S('info/profile/info_profile_top_bar.cpp'),
        ('	const auto add = circle.width() * 9 / 20;\n', '	const auto add = circle.width() * 7 / 20;\n'),
        ('''	auto giftPos = QPointF(
		acx + std::cos(angle) * style::ConvertScale(112),
		acy + std::sin(angle) * style::ConvertScale(47));
''', '''	auto giftPos = QPointF(
		acx + std::cos(angle) * style::ConvertScale(112),
		acy + std::sin(angle) * style::ConvertScale(47));
	{
		// The first two are in the middle, then above, then below.
		constexpr double kWide[][2] = { { 146, 4 }, { 112, -30 }, { 114, 38 } };
		constexpr double kThin[][2] = { { 138, 16 }, { 112, -18 }, { 112, 46 } };
		const auto row = (position / 2) % 3;
		const auto one = style::ConvertScale(1000) / 1000.;
		const auto room = std::clamp((width() / one - 324.) / 60., 0., 1.);
		const auto place = [&](int index) {
			return one * (kThin[row][index]
				+ (kWide[row][index] - kThin[row][index]) * room);
		};
		const auto side = (position % 2) ? 1 : -1;
		const auto wave = (_lottiePlayer && !_lottieSingleLoop)
			? std::sin(crl::now() / 900. + position * 1.7)
			: 0.;
		giftPos = QPointF(
			acx + side * place(0),
			acy + place(1) + 3. * one * wave);
	}
'''),
        ('		const auto depth = std::sin(sandGiftAngle(gift.position));\n', '		const auto depth = 0.;\n'),
        ('			const auto scale = (1. + depth * 0.13)\n', '			const auto scale = 1.\n				* (1. + depth * 0.13)\n'))
    # The gifts come out from behind the photo one by one, fly away when it
    # is opened and grow a little under the mouse.
    edit(S('info/profile/info_profile_top_bar.h'),
        ('		QImage lastFrame;\n		int position = 0;\n', '		QImage lastFrame;\n		float64 over = 0.;\n		int position = 0;\n'),
        ('	int _sandGiftPulled = -1;\n', '	int _sandGiftPulled = -1;\n	int _sandGiftOver = -1;\n	void sandDemoGifts();\n'))
    edit(S('info/profile/info_profile_top_bar.cpp'),
        ('		&& !_sandOpenAnimation.animating()\n		&& (bottom >', '		&& !_sandOpenAnimation.animating()\n		&& !(_giftsAppearing && _giftsAppearing->animating())\n		&& (bottom >'),
        ('		_sandOpen ? 1. : 0.,\n		760);\n', '		_sandOpen ? 1. : 0.,\n		860);\n'),
        ('	if (!_sandOpen && !_sandOpenAnimation.animating()) {\n		paintPinnedToTopGifts(true, p, clipBounds, geometry);\n', '''	if (_sandOpenAnimation.animating() && opened < 0.4) {
		paintPinnedToTopGifts(false, p, clipBounds, sandCircle());
		paintPinnedToTopGifts(true, p, clipBounds, sandCircle());
		p.setOpacity(1.);
	} else if (!_sandOpen && !_sandOpenAnimation.animating()) {
		paintPinnedToTopGifts(true, p, clipBounds, geometry);
'''),
        ('''					_giftsAppearing = nullptr;
					_pinnedToTopGiftsFirstTimeShowed = true;
					if (_lottieSingleLoop) {
''', '''					_giftsAppearing = nullptr;
					_pinnedToTopGiftsFirstTimeShowed = true;
					sandPlaceRing();
					if (_lottieSingleLoop) {
'''),
        ('			}, 0., 1., 400, anim::easeOutQuint);\n', '			}, 0., 1., 1000, anim::linear);\n			sandPlaceRing();\n'),
        ('	const auto type = e->type();\n	if (type == QEvent::MouseButtonPress) {\n		const auto mouse = static_cast<QMouseEvent*>(e.get());\n		_sandGiftPress', '''	const auto type = e->type();
	if (type == QEvent::Enter) {
		_sandGiftOver = position;
		update();
	} else if (type == QEvent::Leave) {
		if (_sandGiftOver == position) {
			_sandGiftOver = -1;
		}
		update();
	} else if (type == QEvent::MouseButtonPress) {
		const auto mouse = static_cast<QMouseEvent*>(e.get());
		_sandGiftPress'''),
        ('''		: (_giftsAppearing
			? _progress.current() * _giftsAppearing->value(0.)
			: _progress.current());
''', '''		: _progress.current();
	const auto born = (_giftsAppearing && !_giftsHiding)
		? _giftsAppearing->value(0.)
		: 1.;
	const auto away = sandOpened();
	const auto middle = QRectF(userpicRect).center();
'''),
        ('''		if (!gift.animation
			&& (_lottieSingleLoop ? gift.lastFrame.isNull() : true)) {
''', '''		if (!gift.animation && gift.lastFrame.isNull()) {
'''),
        ('''		const auto giftPos = calculateGiftPosition(
			gift.position,
			progress,
			userpicRect);

		const auto alpha = progress;
''', '''		const auto local = std::clamp(
			(born - gift.position * 0.09) / 0.55,
			0.,
			1.);
		const auto back = local - 1.;
		const auto out = 1. + 2.5 * back * back * back + 1.5 * back * back;
		const auto place = calculateGiftPosition(
			gift.position,
			progress,
			userpicRect);
		const auto giftPos = middle
			+ (place - middle) * (out + away * 1.6);
		const auto wanted = (_sandGiftOver == gift.position) ? 1. : 0.;
		if (std::abs(wanted - gift.over) > 0.01) {
			gift.over += (wanted - gift.over) * 0.2;
			update();
		} else {
			gift.over = wanted;
		}

		const auto alpha = progress
			* std::min(local * 2.5, 1.)
			* std::clamp(1. - away * 2.8, 0., 1.);
'''),
        ('		if (_lottieSingleLoop && !gift.lastFrame.isNull()) {\n			frameToRender', '		if (!gift.animation && !gift.lastFrame.isNull()) {\n			frameToRender'),
        ('				* (1. + depth * 0.13)\n', '				* (1. + depth * 0.13)\n				* (0.35 + 0.65 * out)\n				* (1. + 0.14 * gift.over)\n'),
        ('''	const auto requestDone = crl::guard(this, [=](
			std::vector<Data::SavedStarGift> gifts) {
''', '''	static const auto Demo = !qEnvironmentVariableIsEmpty("SANDGRAM_DEMO");
	if (Demo && peerToUser(_peer->id).bare == 1002) {
		sandDemoGifts();
		return;
	}
	const auto requestDone = crl::guard(this, [=](
			std::vector<Data::SavedStarGift> gifts) {
'''),
        ('float64 TopBar::sandGiftAngle(int position) const {\n', '''// For the pictures of the example chats only, drawn by Sandgram.
void TopBar::sandDemoGifts() {
	if (!_pinnedToTopGifts.empty()) {
		return;
	}
	const auto side = st::infoProfileTopBarGiftSize
		* style::DevicePixelRatio();
	for (auto i = 0; i != 6; ++i) {
		auto entry = PinnedToTopGiftEntry();
		entry.position = i;
		entry.tint = QColor(255, 255, 255);
		entry.lastFrame = Ui::Sand::DemoGift(i, side);
		entry.lastFrame.setDevicePixelRatio(style::DevicePixelRatio());
		entry.button = base::make_unique_q<Ui::AbstractButton>(this);
		entry.button->show();
		entry.button->events(
		) | rpl::on_next([=](not_null<QEvent*> e) {
			sandGiftEvent(i, e);
		}, entry.button->lifetime());
		_pinnedToTopGifts.push_back(std::move(entry));
	}
	updateGiftButtonsGeometry(_progress.current(), userpicGeometry());
	_giftsAppearing = std::make_unique<Ui::Animations::Simple>();
	_giftsAppearing->start([=](float64 value) {
		update();
		if (value >= 1.) {
			_giftsAppearing = nullptr;
			sandPlaceRing();
		}
	}, 0., 1., 1000, anim::linear);
	sandPlaceRing();
}

float64 TopBar::sandGiftAngle(int position) const {
'''))
    edit(S('info/profile/info_profile_top_bar.cpp'),
        ('#include "ui/effects/sand.h"\n', '#include "ui/effects/sand.h"\n#include "ui/effects/sand_demo.h"\n'))
