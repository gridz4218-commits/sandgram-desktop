"""0.18: the Liquid Glass mode, one layer of light above the whole window."""
import os
import shutil


def apply(root, S, edit):
    here = os.path.dirname(os.path.abspath(__file__))
    for name in ('liquid.h', 'liquid.cpp'):
        shutil.copy(os.path.join(here, name), S('ui/effects/sand_' + name))
    edit(os.path.join(root, 'CMakeLists.txt'),
        ('    ui/effects/sand_marks.cpp\n', '    ui/effects/sand_liquid.cpp\n    ui/effects/sand_liquid.h\n    ui/effects/sand_marks.cpp\n'))
    edit(S('ui/effects/sand.cpp'),
        ('#include "ui/effects/sand.h"\n', '#include "ui/effects/sand.h"\n\n#include "ui/effects/sand_liquid.h"\n#include "ui/round_rect.h"\n'))
    library(root, edit)
    places(S, edit)
    pictures(S, edit)
    settings(S, edit)
    lighter(S, edit)


def library(root, edit):
    lib = lambda name: os.path.join(root, 'lib_ui', 'ui', *name.split('/'))
    edit(lib('round_rect.h'),
        ('class RoundRect final {\n', '''// Set by Sandgram only in the mode of glass.
inline void (*SandGlass)(
	QPainter &p,
	const QRect &rect,
	double radius,
	const QColor &color,
	double opacity) = nullptr;
inline void (*SandCover)(QPainter &p, const QRect &rect, bool again) = nullptr;

class RoundRect final {
'''))
    edit(lib('round_rect.cpp'),
        ('	DrawRoundedRect(p, rect, _color, _corners, parts);\n', '''	if (SandGlass && (parts & RectPart::Full) == RectPart::Full) {
		SandGlass(
			p,
			rect,
			_corners[0].width() / double(style::DevicePixelRatio()),
			_color->c,
			1.);
	}
	DrawRoundedRect(p, rect, _color, _corners, parts);
'''))
    edit(lib('layers/box_layer_widget.cpp'),
        ('	const auto clip = e->rect();\n	const auto paintTopRounded', '''	const auto clip = e->rect();
	if (Ui::SandGlass) {
		Ui::SandGlass(p, rect(), st::boxRadius, st().bg->c, 1.);
	}
	const auto paintTopRounded'''))
    edit(lib('layers/layer_widget.cpp'),
        ('#include "ui/painter.h"\n', '#include "ui/painter.h"\n#include "ui/round_rect.h"\n'),
        ('		p.drawPixmap(0, 0, _bodyCache);\n', '''		p.drawPixmap(0, 0, _bodyCache);
		if (Ui::SandCover) {
			Ui::SandCover(p, rect(), true);
		}
'''),
        ('	if (!layerBox.isEmpty() && !_specialLayerCache.isNull() && overSpecialOpacity < bgOpacity) {\n', '''	if (Ui::SandCover) {
		Ui::SandCover(p, rect(), false);
	}
	if (!layerBox.isEmpty() && !_specialLayerCache.isNull() && overSpecialOpacity < bgOpacity) {
'''),
        ('''			cacheTop,
			width(),
			_specialLayerCache);
''', '''			cacheTop,
			width(),
			_specialLayerCache);
		if (Ui::SandGlass) {
			Ui::SandGlass(p, specialLayerBox, st::boxRadius, st::windowBg->c, 1.);
		}
'''),
        ('''			layerBox.topLeft() - QPoint(extend.left(), extend.top()),
			width(),
			_layerCache);
''', '''			layerBox.topLeft() - QPoint(extend.left(), extend.top()),
			width(),
			_layerCache);
		if (Ui::SandGlass) {
			Ui::SandGlass(p, layerBox, st::boxRadius, st::windowBg->c, 1.);
		}
'''))
    # Menus and panels are glass while they grow as well.
    edit(lib('effects/panel_animation.cpp'),
        ('#include "ui/effects/panel_animation.h"\n', '#include "ui/effects/panel_animation.h"\n\n#include "ui/round_rect.h"\n#include "styles/palette.h"\n'),
        ('''outerBottom - outerTop));

	return state;
''', '''outerBottom - outerTop));
	if (SandGlass) {
		SandGlass(
			p,
			QRect(
				style::rtlpoint(
					x + (frameRight - frameWidth) / pixelRatio,
					y + (frameBottom - frameHeight) / pixelRatio,
					outerWidth),
				QSize(state.width, state.height)),
			_cornerRadius,
			st::windowBg->c,
			opacity);
	}

	return state;
'''))
    edit(lib('widgets/inner_dropdown.cpp'),
        ('#include "ui/widgets/inner_dropdown.h"\n', '#include "ui/widgets/inner_dropdown.h"\n\n#include "ui/round_rect.h"\n#include "styles/palette.h"\n'),
        ('		p.drawPixmap(0, 0, _cache);\n', '''		p.drawPixmap(0, 0, _cache);
		if (SandGlass) {
			SandGlass(
				p,
				rect().marginsRemoved(_st.padding),
				st::innerDropdownRadius,
				st::windowBg->c,
				1.);
		}
'''))
    glass = '''		if (SandGlass) {
			SandGlass(p, _inner, _st.radius, _st.menu.itemBg->c, 1.);
		}
'''
    edit(lib('widgets/popup_menu.cpp'),
        ('#include "ui/widgets/popup_menu.h"\n', '#include "ui/widgets/popup_menu.h"\n\n#include "ui/round_rect.h"\n'),
        ('		p.drawPixmap(0, 0, _cache);\n	} else if (_hiding || isHidden()) {\n', '		p.drawPixmap(0, 0, _cache);\n' + glass + '	} else if (_hiding || isHidden()) {\n'),
        ('	} else {\n		paintBg(p);\n	}\n', '	} else {\n		paintBg(p);\n' + glass + '	}\n'))


def places(S, edit):
    glass = '''		if (Ui::SandGlass) {
			Ui::SandGlass(
				p,
				innerRect(),
				st::emojiPanRadius,
				st::emojiPanBg->c,
				1.);
		}
'''
    edit(S('chat_helpers/tabbed_panel.cpp'),
        ('#include "chat_helpers/tabbed_panel.h"\n', '#include "chat_helpers/tabbed_panel.h"\n\n#include "ui/round_rect.h"\n'),
        ('		p.drawPixmap(0, 0, _cache);\n', '		p.drawPixmap(0, 0, _cache);\n' + glass),
        ('		_shadow.paint(p, innerRect(), st::emojiPanRadius);\n	}\n}', '		_shadow.paint(p, innerRect(), st::emojiPanRadius);\n' + glass + '	}\n}'))
    edit(S('dialogs/dialogs_widget.cpp'),
        ('#include "dialogs/dialogs_widget.h"\n', '#include "dialogs/dialogs_widget.h"\n\n#include "ui/effects/sand_liquid.h"\n'),
        ('''		p.setClipRect(r);
	}
	if (_showAnimation) {
''', '''		p.setClipRect(r);
	}
	if (_layout == Layout::Main) {
		// The same border as the black corners above the rows have.
		Liquid::Glass(p, rect().marginsRemoved({
			0,
			style::ConvertScale(6),
			style::ConvertScale(4),
			style::ConvertScale(16) }), style::ConvertScale(27));
	}
	if (_showAnimation) {
'''))
    # The card of a profile is one piece, its parts add nothing.
    edit(S('info/info_layer_widget.cpp'),
        ('#include "info/info_layer_widget.h"\n', '#include "info/info_layer_widget.h"\n\n#include "ui/effects/sand_liquid.h"\n'),
        ('void LayerWidget::setupHeightConsumers() {\n', 'void LayerWidget::setupHeightConsumers() {\n	Liquid::Keep(this, st::boxRadius);\n'),
        ('	if (sandNavWidth()) {\n		Ui::Sand::PaintPanel(p, rect(), Ui::Sand::Bg(), radius);\n', '''	const auto pause = Liquid::Pause();
	if (sandNavWidth()) {
		Ui::Sand::PaintPanel(p, rect(), Ui::Sand::Bg(), radius);
'''))
    # Photos have to be seen as they are.
    edit(S('media/view/media_view_overlay_widget.cpp'),
        ('	_window->setTitle(tr::lng_mediaview_title(tr::now));\n', '	_window->setProperty("sandNoLiquid", true);\n	_window->setTitle(tr::lng_mediaview_title(tr::now));\n'))
    edit(S('media/view/media_view_pip.cpp'),
        ('void PipPanel::init() {\n', 'void PipPanel::init() {\n	widget()->setProperty("sandNoLiquid", true);\n'))
    edit(S('editor/photo_editor_content.cpp'),
        ('#include "editor/photo_editor_content.h"\n', '#include "editor/photo_editor_content.h"\n\n#include "ui/effects/sand_liquid.h"\n'),
        ('		p.fillRect(clip, Qt::transparent);\n', '		p.fillRect(clip, Qt::transparent);\n		Liquid::Photo(p, rect(), 0.);\n'))


def pictures(S, edit):
    header = '\n#include "ui/chat/chat_style_radius.h"\n#include "ui/effects/sand_liquid.h"\n'
    corners = '''{
				double(Ui::BubbleCornerRadius(%s.topLeft)),
				double(Ui::BubbleCornerRadius(%s.topRight)),
				double(Ui::BubbleCornerRadius(%s.bottomLeft)),
				double(Ui::BubbleCornerRadius(%s.bottomRight)) }'''
    edit(S('history/view/media/history_view_photo.cpp'),
        ('#include "history/view/media/history_view_photo.h"\n', '#include "history/view/media/history_view_photo.h"\n' + header),
        ('			fillImageShadow(p, rthumb, *rounding, context);\n		}\n', '			fillImageShadow(p, rthumb, *rounding, context);\n		}\n		const auto sandRound = rounding.value_or(Ui::BubbleRounding());\n		Liquid::Photo(p, rthumb, Liquid::Corners' + corners.replace('%s', 'sandRound') + ');\n'),
        ('		p.drawPixmap(geometry, *cache);\n', '		p.drawPixmap(geometry, *cache);\n		Liquid::Photo(p, geometry, Liquid::Corners' + corners.replace('%s', 'rounding') + ');\n'))
    edit(S('history/view/media/history_view_gif.cpp'),
        ('#include "history/view/media/history_view_gif.h"\n', '#include "history/view/media/history_view_gif.h"\n' + header),
        ('	if (isRound && !mediaEditor) {\n		paintRoundPlaybackProgress(', '''	if (!skipDrawingContent) {
		if (isRound) {
			Liquid::Photo(p, rthumb, rthumb.width() / 2.);
		} else {
			const auto sandRound = rounding.value_or(Ui::BubbleRounding());
			Liquid::Photo(p, rthumb, Liquid::Corners''' + corners.replace('%s', 'sandRound') + ''');
		}
	}
	if (isRound && !mediaEditor) {
		paintRoundPlaybackProgress('''),
        ('		p.drawPixmap(geometry, *cache);\n', '		p.drawPixmap(geometry, *cache);\n		Liquid::Photo(p, geometry, Liquid::Corners' + corners.replace('%s', 'rounding') + ');\n'))
    edit(S('data/data_peer.cpp'),
        ('#include "data/data_peer.h"\n', '#include "data/data_peer.h"\n\n#include "ui/effects/sand_liquid.h"\n'),
        ('	p.drawImage(QRect(context.position, QSize(size, size)), view.cached);\n', '''	p.drawImage(QRect(context.position, QSize(size, size)), view.cached);
	if (cloud && context.shape == Ui::PeerUserpicShape::Circle) {
		Liquid::Photo(
			p,
			QRect(context.position, QSize(size, size)),
			size / 2.);
	}
'''))


def settings(S, edit):
    edit(S('settings/sections/settings_main.cpp'),
        ('#include "ui/effects/sand.h"\n', '#include "ui/effects/sand.h"\n#include "ui/effects/sand_liquid.h"\n'),
        ('	builder.addSubsectionTitle(rpl::single(Ui::Sand::Word("Interface size", "Размер интерфейса")));\n', '''	SandLiquid(builder);
	builder.addSubsectionTitle(rpl::single(Ui::Sand::Word("Interface size", "Размер интерфейса")));
'''),
        ('void BuildSandgram0(SectionBuilder &builder) {\n', '''// The mode is chosen once for the whole start, so it needs a restart.
void SandLiquid(SectionBuilder &builder) {
	const auto window = builder.controller();
	const auto toggles = std::make_shared<rpl::event_stream<bool>>();
	const auto button = builder.addButton({
		.id = u"sandgram/liquid"_q,
		.title = rpl::single(u"Liquid Glass"_q),
		.icon = { &st::menuIconPalette },
		.toggled = toggles->events_starting_with(Liquid::On()),
		.keywords = { u"sandgram"_q, u"glass"_q, u"стекло"_q },
	});
	if (button) {
		button->toggledChanges() | rpl::filter([=](bool on) {
			return on != Liquid::On();
		}) | rpl::on_next([=](bool on) {
			window->show(Ui::MakeConfirmBox({
				.text = on
					? Ui::Sand::Word(
						"Sandgram will restart and become glass.",
						"Sandgram перезапустится и станет стеклянным.")
					: Ui::Sand::Word(
						"Sandgram will restart with the usual look.",
						"Sandgram перезапустится в обычном виде."),
				.confirmed = [=] {
					Liquid::SetWanted(on);
					Core::Restart();
				},
				.cancelled = crl::guard(button, [=](Fn<void()> close) {
					toggles->fire(!on);
					close();
				}),
				.confirmText = tr::lng_settings_restart_now(),
			}));
		}, button->lifetime());
	}
	if (Liquid::On()) {
		SandSwitch(builder, u"sandgram/liquid-waves"_q, Ui::Sand::Word("Waves on the glass", "Волны по стеклу"), &st::menuIconCustomize, Liquid::Ripples(), [](bool on) { Liquid::SetRipples(on); }, { u"sandgram"_q, u"waves"_q, u"волны"_q });
	}
	builder.addDividerText(rpl::single(Ui::Sand::Word(
		"The glass takes its colors from your desktop picture. The picture stays on this computer.",
		"Стекло берёт цвета с обоев рабочего стола. Обои никуда не отправляются.")));
	builder.addSkip();
}

void BuildSandgram0(SectionBuilder &builder) {
'''))


def lighter(S, edit):
    # Without the internet two small circles made the whole window go to the
    # screen sixty times a second. Twenty are enough, both at one moment.
    edit(S('window/window_connecting_widget.cpp'),
        ('	if (!anim::Disabled()) {\n		_animationStepRequests.fire({});\n', '''	static auto Slot = crl::time(0);
	const auto slot = crl::now() / 50;
	if (!anim::Disabled() && std::exchange(Slot, slot) != slot) {
		_animationStepRequests.fire({});
'''))
    edit(S('history/view/history_view_top_bar_widget.cpp'),
        ('	if (!anim::Disabled()) {\n		updateConnectingState();\n', '''	static auto Slot = crl::time(0);
	const auto slot = crl::now() / 50;
	if (!anim::Disabled() && std::exchange(Slot, slot) != slot) {
		updateConnectingState();
'''))
