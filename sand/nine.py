"""0.09: the photo is on top, one menu, accounts, snow with its own life."""
import os


def apply(root, S, edit):
    # The own photo is above the folders.
    edit(S('window/window_filters_menu.cpp'),
        ('		_sandMe.setGeometry(left, bottom - circle, circle, circle);\n', '		_sandMe.setGeometry(\n			left,\n			st::sandRailTop + st::sandRailPadding,\n			circle,\n			circle);\n'),
        ('		const auto menuTop = _sandMe.y() - st::sandRailPadding;\n', '		const auto menuTop = bottom;\n'),
        ('		const auto top = st::sandRailTop\n			+ st::sandRailPadding\n', '		const auto top = _sandMe.y()\n			+ circle\n			+ st::sandRailPadding * 2\n'),
        ('	_sandMe.paintRequest(\n', """	// The right button opens the next account at once.
	_sandMe.events(
	) | rpl::on_next([=](not_null<QEvent*> e) {
		if (e->type() == QEvent::MouseButtonPress
			&& static_cast<QMouseEvent*>(e.get())->button()
				== Qt::RightButton) {
			SandMenu::NextAccount(_session);
		}
	}, _sandMe.lifetime());
	_sandMe.paintRequest(
"""))
    # The side menu of Telegram is not used any more.
    edit(S('mainwindow.cpp'),
        ('#include "mainwindow.h"\n', '#include "mainwindow.h"\n\n#include "ui/effects/sand_menu.h"\n'),
        ('	if (isHidden()) showFromTray();\n\n	ensureLayerCreated();\n	_layer->showMainMenu(\n		object_ptr<Window::MainMenu>(body(), sessionController()),\n		anim::type::normal);\n', '	if (isHidden()) showFromTray();\n\n	if (const auto controller = sessionController()) {\n		SandMenu::Show(controller, QPoint());\n	}\n'))
    # The second click of a double click does not close what has just opened.
    edit(os.path.join(root, 'lib_ui', 'ui', 'layers', 'layer_widget.cpp'),
        ('void LayerStackWidget::mousePressEvent(QMouseEvent *e) {\n', 'void LayerStackWidget::mousePressEvent(QMouseEvent *e) {\n	if (e->type() == QEvent::MouseButtonDblClick) {\n		return;\n	}\n'))
    # Sand or snowflakes from the letters.
    edit(S('settings/sections/settings_main.cpp'),
        ('			Ui::Sand::SetTypingSparks(on);\n		}, sparks->lifetime());\n	}\n', """			Ui::Sand::SetTypingSparks(on);
		}, sparks->lifetime());
	}
	{
		const auto snow = std::make_shared<rpl::variable<bool>>(
			Ui::Sand::TypingSnow());
		builder.addButton({
			.id = u"sandgram/typing-kind"_q,
			.title = rpl::single(Ui::Sand::Word(
				"What flies from the letters",
				"Что летит из-под букв")),
			.icon = { &st::menuIconEdit },
			.label = snow->value() | rpl::map([](bool on) {
				return on
					? Ui::Sand::Word("snowflakes", "снежинки")
					: Ui::Sand::Word("sand", "песок");
			}),
			.onClick = [=] {
				*snow = !snow->current();
				Ui::Sand::SetTypingSnow(snow->current());
			},
			.keywords = { u"sandgram"_q, u"typing"_q, u"snow"_q },
		});
	}
"""))
