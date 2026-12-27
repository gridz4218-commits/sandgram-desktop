/*
Sandgram: pinned messages as a capsule under the header. By woyd (@alacud).
License: GPL-3.0-or-later with OpenSSL exception, same as Telegram Desktop.
*/
#pragma once

#include "base/unique_qptr.h"
#include "data/data_msg_id.h"
#include "data/data_sparse_ids.h"
#include "ui/chat/message_bar.h"
#include "ui/effects/animations.h"
#include "ui/effects/sand_soft.h"
#include "ui/rp_widget.h"
#include "ui/text/text.h"

namespace Main {
class Session;
} // namespace Main

namespace SandPins {

// The whole width under the header, only the capsules are painted.
class Row final : public Ui::RpWidget {
public:
	explicit Row(QWidget *parent);

	// The messages below the header, in coordinates of the chat.
	void setUnder(QWidget *chat, Fn<void(QPainter&, QRect)> under);

	// Empty content hides the capsule.
	void setContent(Ui::MessageBarContent content);
	void setTranslate(const QString &phrase, bool translated);
	void setButton(base::unique_qptr<Ui::RpWidget> button);

	void setPressed(Fn<void()> callback);
	void setMenu(Fn<void()> callback);
	void setTranslatePressed(Fn<void()> callback);
	void setTranslateMenu(Fn<void()> callback);
	void setTranslateHide(Fn<void()> callback);

	[[nodiscard]] bool pinned() const {
		return _pinned;
	}
	[[nodiscard]] QRect capsule() const;

protected:
	int resizeGetHeight(int newWidth) override;
	void paintEvent(QPaintEvent *e) override;
	void mouseMoveEvent(QMouseEvent *e) override;
	void mousePressEvent(QMouseEvent *e) override;
	void mouseReleaseEvent(QMouseEvent *e) override;
	void leaveEventHook(QEvent *e) override;

private:
	enum class Zone : char {
		None,
		Pinned,
		Translate,
		Hide,
	};

	[[nodiscard]] bool translateAlone() const;
	[[nodiscard]] QRect translateRect() const;
	[[nodiscard]] QRect hideRect() const;
	[[nodiscard]] int fullWidth() const;
	[[nodiscard]] int textWidth() const;
	[[nodiscard]] int capsuleWidth() const;
	[[nodiscard]] int wantedWidth() const;
	[[nodiscard]] Zone find(QPoint point) const;
	void relayout();
	void placeButton();
	void setOver(Zone zone);

	QWidget *_chat = nullptr;
	Fn<void(QPainter&, QRect)> _under;
	Ui::Text::String _text;
	QString _number;
	std::shared_ptr<Ui::DynamicImage> _preview;
	bool _pinned = false;
	int _count = 0;
	QString _phrase;
	bool _translated = false;
	base::unique_qptr<Ui::RpWidget> _button;
	Fn<void()> _press;
	Fn<void()> _menu;
	Fn<void()> _translatePress;
	Fn<void()> _translateMenu;
	Fn<void()> _translateHide;
	Zone _over = Zone::None;
	Zone _down = Zone::None;
	Ui::Animations::Simple _shown;
	Ui::Animations::Simple _wide;
	int _wideTo = 0;
	Ui::Sand::Soft _soft;
	Ui::Animations::Simple _swap;
	Ui::Text::String _textWas;
	int _index = 0;
	bool _swapUp = false;

};

// All the pinned messages, the capsule grows into this list.
void ShowList(
	not_null<Ui::RpWidget*> chat,
	QRect capsule,
	not_null<Main::Session*> session,
	SparseIdsMergedSlice::Key key,
	FullMsgId current,
	Fn<void(FullMsgId)> chosen,
	Fn<void()> all);

} // namespace SandPins
