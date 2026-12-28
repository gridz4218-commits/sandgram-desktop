"""0.14: less painting, the photo with badges, gifts in the light theme."""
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
